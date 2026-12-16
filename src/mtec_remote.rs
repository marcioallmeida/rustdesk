//! GestaoTI Remote: tela "Em manutencao", politica vinda do painel e inventario do computador.
//!
//! - A politica (`mtec_policy`) chega no sinal enviado ao painel e fica nas opcoes do programa.
//! - Ao entrar um acesso remoto, o computador mostra a tela "Em manutencao" (modo de privacidade,
//!   com a DLL propria em `mtec/TopMostWindow`): texto e logo vem de arquivos gravados ao lado da DLL.
//! - O inventario (`mtec_inv`) segue com os dados do computador e e pedido pelo painel, a pedido do
//!   Sistema de OS. Le so informacoes do computador, direto das funcoes do Windows.

use hbb_common::{base64, config::Config, log, tokio};
use serde_json::{json, Value};
use std::{
    sync::{
        atomic::{AtomicBool, Ordering},
        Mutex,
    },
    time::{Duration, Instant},
};
use winapi::um::{
    fileapi::{CreateFileW, OPEN_EXISTING},
    handleapi::{CloseHandle, INVALID_HANDLE_VALUE},
    ioapiset::DeviceIoControl,
    sysinfoapi::GetSystemFirmwareTable,
    winnt::{FILE_SHARE_READ, FILE_SHARE_WRITE, HANDLE},
};

pub const OPT_POLICY: &str = "mtec-policy";
// "2": a politica ganhou a transparencia; o programa atualizado pede a politica de novo ao painel
pub const OPT_POLICY_REV: &str = "mtec-policy-rev2";

const OVERLAY_TEXT_FILE: &str = "mtec_overlay.txt";
const OVERLAY_LOGO_FILE: &str = "mtec_overlay_logo.png";
const DEFAULT_TEXT: &str = "Em manuten\u{e7}\u{e3}o";
const DEFAULT_TRANSPARENCY: u64 = 50;
const MAX_TRANSPARENCY: u64 = 90;
const INVENTORY_CACHE: Duration = Duration::from_secs(15 * 60);

/// Politica da tela "Em manutencao" definida no painel do cliente.
#[derive(Clone, Debug)]
pub struct Policy {
    pub text: String,
    /// bloqueia teclado e mouse de quem esta no computador enquanto a tela aparece
    pub block: bool,
    /// transparencia do fundo escuro, em %: 0 = preto, 90 = quase sem escurecer
    pub transparency: u64,
}

/// Politica da tela automatica, ou `None` (desligada, ou o painel ainda nao informou nada).
pub fn overlay_policy() -> Option<Policy> {
    let v = stored_policy();
    if !v["on"].as_bool().unwrap_or(false) {
        return None;
    }
    Some(screen_policy())
}

/// Texto e bloqueio da tela, mesmo com a automatica desligada (ativacao manual).
pub fn screen_policy() -> Policy {
    let v = stored_policy();
    Policy {
        text: clean_text(v["text"].as_str().unwrap_or("")),
        block: v["block"].as_bool().unwrap_or(true),
        transparency: clean_transparency(&v["transparency"]),
    }
}

fn clean_transparency(value: &Value) -> u64 {
    value
        .as_u64()
        .unwrap_or(DEFAULT_TRANSPARENCY)
        .min(MAX_TRANSPARENCY)
}

fn stored_policy() -> Value {
    serde_json::from_str(&Config::get_option(OPT_POLICY)).unwrap_or(Value::Null)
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

/// Guarda a politica recebida: `{"on", "text", "block", "transparency", "rev"}`. A versao so e gravada se tudo veio certo.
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
        "transparency": clean_transparency(&data["transparency"]),
    });
    Config::set_option(OPT_POLICY.to_owned(), stored.to_string());
    Config::set_option(OPT_POLICY_REV.to_owned(), rev.to_owned());
    log::info!("maintenance screen policy updated by the panel");
}

/// Grava, ao lado do programa, o que a DLL desenha: texto, logo do cliente e escurecimento.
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
    // opacidade do preto, de 0 a 255, a partir da transparencia em %
    let alpha = ((100 - policy.transparency.min(MAX_TRANSPARENCY)) * 255 + 50) / 100;
    let content = format!(
        "{}\n{}\n{}\n",
        policy.text,
        if has_logo { OVERLAY_LOGO_FILE } else { "" },
        alpha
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
//
// Lido direto das funcoes do Windows (SMBIOS, discos e interfaces de rede): nenhum outro programa
// e executado.
// ------------------------------------------------------------------------------------------

static INVENTORY: Mutex<Option<(Instant, Value)>> = Mutex::new(None);
static INVENTORY_FORCE: AtomicBool = AtomicBool::new(false);

/// O painel pediu os dados de novo: da proxima vez o inventario e lido outra vez.
pub fn request_inventory_refresh() {
    INVENTORY_FORCE.store(true, Ordering::SeqCst);
}

/// Limpa textos que os fabricantes deixam sem preencher.
fn clean_field(value: &str) -> String {
    let s: String = value
        .chars()
        .map(|c| if c.is_control() { ' ' } else { c })
        .take(150)
        .collect();
    let s = s.trim();
    const EMPTY: [&str; 8] = [
        "to be filled by o.e.m.",
        "default string",
        "system serial number",
        "not specified",
        "not applicable",
        "none",
        "0",
        "o.e.m.",
    ];
    if EMPTY.iter().any(|e| s.eq_ignore_ascii_case(e)) {
        String::new()
    } else {
        s.to_owned()
    }
}

/// Fabricante, modelo e numero de serie, da tabela SMBIOS (registro do tipo 1).
fn system_info() -> Option<(String, String, String)> {
    const RSMB: u32 = 0x5253_4D42; // 'RSMB'
    let size = unsafe { GetSystemFirmwareTable(RSMB, 0, std::ptr::null_mut(), 0) };
    if size <= 8 || size > 1_000_000 {
        return None;
    }
    let mut buf = vec![0u8; size as usize];
    let read = unsafe { GetSystemFirmwareTable(RSMB, 0, buf.as_mut_ptr() as _, size) };
    if read == 0 || read > size {
        return None;
    }
    // cabecalho de 8 bytes (RawSMBIOSData) e depois as estruturas
    let table = &buf[8..read as usize];
    let mut pos = 0usize;
    while pos + 4 <= table.len() {
        let kind = table[pos];
        let len = table[pos + 1] as usize;
        if len < 4 || pos + len > table.len() {
            break;
        }
        // depois da parte fixa vem os textos, terminados por dois zeros
        let mut end = pos + len;
        while end + 1 < table.len() && !(table[end] == 0 && table[end + 1] == 0) {
            end += 1;
        }
        if kind == 1 && len >= 8 {
            let strings: Vec<&[u8]> = table[pos + len..end].split(|b| *b == 0).collect();
            let text = |offset: usize| -> String {
                let index = table[pos + offset] as usize;
                if index == 0 || index > strings.len() {
                    return String::new();
                }
                clean_field(&String::from_utf8_lossy(strings[index - 1]))
            };
            return Some((text(4), text(5), text(7)));
        }
        if kind == 127 {
            break;
        }
        pos = end + 2;
    }
    None
}

/// Consulta um disco (sem abrir o conteudo: acesso zero).
fn query_disk(handle: HANDLE, code: u32, input: &[u8], output: &mut [u8]) -> usize {
    let mut returned: u32 = 0;
    let ok = unsafe {
        DeviceIoControl(
            handle,
            code,
            if input.is_empty() {
                std::ptr::null_mut()
            } else {
                input.as_ptr() as _
            },
            input.len() as u32,
            output.as_mut_ptr() as _,
            output.len() as u32,
            &mut returned,
            std::ptr::null_mut(),
        )
    };
    if ok == 0 {
        0
    } else {
        returned as usize
    }
}

/// Descricao de um disco fixo ("SSD NVMe 512 GB"), ou `None` (nao existe, USB, removivel, virtual).
fn disk_description(index: u32) -> Option<String> {
    const IOCTL_DISK_GET_DRIVE_GEOMETRY_EX: u32 = 0x0007_00A0;
    const IOCTL_STORAGE_QUERY_PROPERTY: u32 = 0x002D_1400;
    let name: Vec<u16> = format!("\\\\.\\PhysicalDrive{}", index)
        .encode_utf16()
        .chain(Some(0))
        .collect();
    let handle = unsafe {
        CreateFileW(
            name.as_ptr(),
            0,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            std::ptr::null_mut(),
            OPEN_EXISTING,
            0,
            std::ptr::null_mut(),
        )
    };
    if handle == INVALID_HANDLE_VALUE {
        return None;
    }
    // STORAGE_PROPERTY_QUERY { PropertyId, QueryType = 0 }
    let mut device = [0u8; 1024];
    let device_len = query_disk(
        handle,
        IOCTL_STORAGE_QUERY_PROPERTY,
        &[0u8; 12],
        &mut device,
    );
    let mut penalty_query = [0u8; 12];
    penalty_query[0] = 7; // StorageDeviceSeekPenaltyProperty
    let mut penalty = [0u8; 12];
    let penalty_len = query_disk(
        handle,
        IOCTL_STORAGE_QUERY_PROPERTY,
        &penalty_query,
        &mut penalty,
    );
    let mut geometry = [0u8; 256];
    let geometry_len = query_disk(handle, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, &[], &mut geometry);
    unsafe {
        CloseHandle(handle);
    }

    let (removable, bus) = if device_len >= 32 {
        let mut bus = [0u8; 4];
        bus.copy_from_slice(&device[28..32]);
        (device[10] != 0, u32::from_le_bytes(bus))
    } else {
        (false, 0)
    };
    // 7 = USB, 14 = virtual, 15 = disco virtual em arquivo
    if removable || bus == 7 || bus == 14 || bus == 15 {
        return None;
    }
    if geometry_len < 32 {
        return None;
    }
    let mut size = [0u8; 8];
    size.copy_from_slice(&geometry[24..32]); // DISK_GEOMETRY_EX.DiskSize
    let gb = (u64::from_le_bytes(size) as f64 / 1_000_000_000.0).round();
    if gb < 1.0 {
        return None;
    }
    let size_text = if gb >= 1000.0 {
        format!("{} TB", (gb / 100.0).round() / 10.0)
    } else {
        format!("{} GB", gb)
    };
    let kind = if bus == 17 {
        "SSD NVMe"
    } else if penalty_len >= 9 && penalty[8] == 0 {
        "SSD"
    } else if penalty_len >= 9 {
        "HDD"
    } else {
        ""
    };
    Some(format!("{} {}", kind, size_text).trim().to_owned())
}

/// IP e MAC da interface usada para sair para a rede.
fn network_info() -> (String, String) {
    // "conectar" um UDP so escolhe a rota: nada e enviado
    let local = std::net::UdpSocket::bind("0.0.0.0:0")
        .and_then(|socket| {
            socket.connect("8.8.8.8:80")?;
            socket.local_addr()
        })
        .ok();
    let Some(std::net::IpAddr::V4(ip)) = local.map(|a| a.ip()) else {
        return (String::new(), String::new());
    };
    let mut mac = String::new();
    for interface in default_net::get_interfaces() {
        if interface.ipv4.iter().any(|x| x.addr == ip) {
            if let Some(address) = interface.mac_addr {
                mac = address.address().to_uppercase();
            }
            break;
        }
    }
    (ip.to_string(), mac)
}

fn read_inventory() -> Option<Value> {
    let mut inv = serde_json::Map::new();
    let mut put = |key: &str, value: String| {
        if !value.is_empty() {
            inv.insert(key.to_owned(), Value::String(value));
        }
    };
    if let Some((manufacturer, model, serial)) = system_info() {
        put("fabricante", manufacturer);
        put("modelo", model);
        put("numero_serie", serial);
    }
    let disks: Vec<String> = (0..16).filter_map(disk_description).collect();
    put("armazenamento", clean_field(&disks.join(" + ")));
    let (ip, mac) = network_info();
    put("ip_address", ip);
    put("mac_address", mac);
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
