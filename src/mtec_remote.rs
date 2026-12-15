//! GestaoTI Remote: tela "Em manutencao", politica vinda do painel e inventario do computador.
//!
//! - A politica (`mtec_policy`) chega no sinal enviado ao painel e fica nas opcoes do programa.
//! - Ao entrar um acesso remoto, o computador mostra a tela "Em manutencao" (modo de privacidade,
//!   com a DLL propria em `mtec/TopMostWindow`): texto e logo vem de arquivos gravados ao lado da DLL.
//! - O inventario (`mtec_inv`) segue com os dados do computador e e pedido pelo painel, a pedido do
//!   Sistema de OS. Le so informacoes do computador, com um script fixo (nada vem de fora).

use hbb_common::{base64, config::Config, log, tokio};
use serde_json::{json, Value};
use std::{
    io::Read,
    process::{Command, Stdio},
    sync::{
        atomic::{AtomicBool, Ordering},
        Mutex,
    },
    time::{Duration, Instant},
};

pub const OPT_POLICY: &str = "mtec-policy";
pub const OPT_POLICY_REV: &str = "mtec-policy-rev";

const OVERLAY_TEXT_FILE: &str = "mtec_overlay.txt";
const OVERLAY_LOGO_FILE: &str = "mtec_overlay_logo.png";
const DEFAULT_TEXT: &str = "Em manuten\u{e7}\u{e3}o";
const INVENTORY_CACHE: Duration = Duration::from_secs(15 * 60);
const INVENTORY_TIMEOUT: Duration = Duration::from_secs(40);

/// Politica da tela "Em manutencao" definida no painel do cliente.
#[derive(Clone, Debug)]
pub struct Policy {
    pub text: String,
    /// bloqueia teclado e mouse de quem esta no computador enquanto a tela aparece
    pub block: bool,
}

/// Politica ligada, ou `None` (desligada, ou o painel ainda nao informou nada).
pub fn overlay_policy() -> Option<Policy> {
    let raw = Config::get_option(OPT_POLICY);
    if raw.is_empty() {
        return None;
    }
    let v: Value = serde_json::from_str(&raw).ok()?;
    if !v["on"].as_bool().unwrap_or(false) {
        return None;
    }
    Some(Policy {
        text: clean_text(v["text"].as_str().unwrap_or("")),
        block: v["block"].as_bool().unwrap_or(true),
    })
}

fn clean_text(text: &str) -> String {
    let t: String = text
        .chars()
        .map(|c| if c.is_control() { ' ' } else { c })
        .take(80)
        .collect();
    let t = t.trim().to_owned();
    if t.is_empty() {
        DEFAULT_TEXT.to_owned()
    } else {
        t
    }
}

/// Guarda a politica recebida: `{"on", "text", "block", "rev"}`. A versao so e gravada se tudo veio certo.
pub fn apply_policy(data: Value) {
    let (Some(on), Some(rev)) = (data["on"].as_bool(), data["rev"].as_str()) else {
        return;
    };
    if rev.is_empty() || rev.len() > 64 {
        return;
    }
    let stored = json!({
        "on": on,
        "text": clean_text(data["text"].as_str().unwrap_or("")),
        "block": data["block"].as_bool().unwrap_or(true),
    });
    Config::set_option(OPT_POLICY.to_owned(), stored.to_string());
    Config::set_option(OPT_POLICY_REV.to_owned(), rev.to_owned());
    log::info!("maintenance screen policy updated by the panel");
}

/// Grava, ao lado do programa, o que a DLL desenha: texto e logo do cliente.
pub fn prepare_overlay(policy: &Policy) {
    let Ok(exe) = std::env::current_exe() else {
        return;
    };
    let Some(dir) = exe.parent() else {
        return;
    };
    let logo_path = dir.join(OVERLAY_LOGO_FILE);
    let mut has_logo = false;
    let logo = Config::get_option("mtec-client-logo");
    if !logo.is_empty() {
        if let Ok(bytes) = base64::decode(&logo) {
            if bytes.len() > 8 && bytes.len() < 200_000 && std::fs::write(&logo_path, &bytes).is_ok() {
                has_logo = true;
            }
        }
    }
    if !has_logo {
        let _ = std::fs::remove_file(&logo_path);
    }
    let content = format!(
        "{}\n{}\n",
        policy.text,
        if has_logo { OVERLAY_LOGO_FILE } else { "" }
    );
    if let Err(e) = std::fs::write(dir.join(OVERLAY_TEXT_FILE), content) {
        log::warn!("failed to write the maintenance screen file: {}", e);
    }
}

// Pedido momentaneo: a tela automatica pode deixar o teclado e o mouse livres (politica do cliente).
static OVERLAY_NO_INPUT_BLOCK: AtomicBool = AtomicBool::new(false);

pub fn set_overlay_no_input_block(value: bool) {
    OVERLAY_NO_INPUT_BLOCK.store(value, Ordering::SeqCst);
}

pub fn overlay_no_input_block() -> bool {
    OVERLAY_NO_INPUT_BLOCK.load(Ordering::SeqCst)
}

// ------------------------------------------------------------------------------------------
// Inventario
// ------------------------------------------------------------------------------------------

static INVENTORY: Mutex<Option<(Instant, Value)>> = Mutex::new(None);
static INVENTORY_FORCE: AtomicBool = AtomicBool::new(false);

/// O painel pediu os dados de novo: da proxima vez o inventario e lido outra vez.
pub fn request_inventory_refresh() {
    INVENTORY_FORCE.store(true, Ordering::SeqCst);
}

const INVENTORY_SCRIPT: &str = r#"
$ErrorActionPreference = 'SilentlyContinue'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
function G($c, $f) { try { if ($f) { @(Get-WmiObject -Class $c -Filter $f) } else { @(Get-WmiObject -Class $c) } } catch { @() } }
function L($t) {
    if ($t -eq $null) { return '' }
    $s = ([string]$t).Trim()
    if ($s -match '^(To Be Filled By O\.E\.M\.|Default string|System Serial Number|Not Specified|Not Applicable|None|0|N/A|O\.E\.M\.)$') { return '' }
    return ($s -replace '[\r\n=]', ' ')
}
function T($b) {
    if (-not $b) { return '' }
    $g = [math]::Round([double]$b / 1000000000)
    if ($g -ge 1000) { return (([string][math]::Round($g / 1000, 1)).Replace(',', '.') + ' TB') }
    return ([string]$g + ' GB')
}
$cs = @(G 'Win32_ComputerSystem')[0]
$bios = @(G 'Win32_BIOS')[0]
$d = @()
$fis = @()
try { $fis = @(Get-WmiObject -Namespace 'root\Microsoft\Windows\Storage' -Class MSFT_PhysicalDisk) } catch { }
if ($fis.Count -gt 0) {
    foreach ($f in $fis) {
        if ($f.BusType -eq 7) { continue }
        $t = ''
        if ($f.MediaType -eq 4) { $t = 'SSD' } elseif ($f.MediaType -eq 3) { $t = 'HDD' }
        if ($f.BusType -eq 17) { $t = 'SSD NVMe' }
        $d += (($t + ' ' + (T $f.Size)).Trim())
    }
} else {
    foreach ($f in (G 'Win32_DiskDrive')) {
        if ($f.InterfaceType -eq 'USB' -or $f.MediaType -match 'Removable|External') { continue }
        $t = ''
        if ($f.Model -match 'SSD|Solid') { $t = 'SSD' }
        $d += (($t + ' ' + (T $f.Size)).Trim())
    }
}
$cfgs = @(G 'Win32_NetworkAdapterConfiguration' 'IPEnabled=True')
$p = $cfgs | Where-Object { $_.DefaultIPGateway } | Select-Object -First 1
if (-not $p) { $p = $cfgs | Select-Object -First 1 }
$ip = ''
$mac = ''
if ($p) {
    $mac = [string]$p.MACAddress
    $ip = [string]($p.IPAddress | Where-Object { $_ -match '^\d{1,3}(\.\d{1,3}){3}$' } | Select-Object -First 1)
}
Write-Output ('fabricante=' + (L $cs.Manufacturer))
Write-Output ('modelo=' + (L $cs.Model))
Write-Output ('numero_serie=' + (L $bios.SerialNumber))
Write-Output ('armazenamento=' + (L ($d -join ' + ')))
Write-Output ('ip_address=' + (L $ip))
Write-Output ('mac_address=' + (L $mac))
"#;

fn read_inventory() -> Option<Value> {
    use std::os::windows::process::CommandExt;
    // -EncodedCommand: o script segue em UTF-16 base64, sem problema de aspas
    let utf16: Vec<u8> = INVENTORY_SCRIPT
        .encode_utf16()
        .flat_map(|u| u.to_le_bytes())
        .collect();
    let encoded = base64::encode(&utf16);
    let mut child = Command::new("powershell.exe")
        .args([
            "-NoProfile",
            "-NonInteractive",
            "-ExecutionPolicy",
            "Bypass",
            "-EncodedCommand",
            encoded.as_str(),
        ])
        .stdin(Stdio::null())
        .stdout(Stdio::piped())
        .stderr(Stdio::null())
        .creation_flags(0x0800_0000) // CREATE_NO_WINDOW
        .spawn()
        .ok()?;
    let mut stdout = child.stdout.take()?;
    // le a saida em outra linha de execucao para poder cortar se o PowerShell travar
    let reader = std::thread::spawn(move || {
        let mut buf = Vec::new();
        let _ = stdout.read_to_end(&mut buf);
        buf
    });
    let begin = Instant::now();
    loop {
        match child.try_wait() {
            Ok(Some(_)) => break,
            Ok(None) => {
                if begin.elapsed() > INVENTORY_TIMEOUT {
                    let _ = child.kill();
                    let _ = child.wait();
                    log::warn!("inventory script timed out");
                    return None;
                }
                std::thread::sleep(Duration::from_millis(200));
            }
            Err(_) => return None,
        }
    }
    let output = reader.join().ok()?;
    let text = String::from_utf8_lossy(&output);
    let mut inv = serde_json::Map::new();
    for line in text.lines() {
        let Some((key, value)) = line.split_once('=') else {
            continue;
        };
        let key = key.trim();
        let value = value.trim();
        if value.is_empty() {
            continue;
        }
        if matches!(
            key,
            "fabricante" | "modelo" | "numero_serie" | "armazenamento" | "ip_address" | "mac_address"
        ) {
            inv.insert(key.to_owned(), Value::String(value.chars().take(150).collect()));
        }
    }
    if inv.is_empty() {
        None
    } else {
        Some(Value::Object(inv))
    }
}

/// Inventario do computador (fabricante, modelo, serie, armazenamento, IP, MAC), com cache de 15 min,
/// exceto quando o painel pediu os dados de novo.
pub async fn inventory() -> Option<Value> {
    let force = INVENTORY_FORCE.swap(false, Ordering::SeqCst);
    if !force {
        if let Some((at, value)) = INVENTORY.lock().unwrap().as_ref() {
            if at.elapsed() < INVENTORY_CACHE {
                return Some(value.clone());
            }
        }
    }
    let value = tokio::task::spawn_blocking(read_inventory).await.ok()??;
    *INVENTORY.lock().unwrap() = Some((Instant::now(), value.clone()));
    Some(value)
}
