//! GestaoTI Remote: o programa so conecta se o computador estiver aprovado na plataforma.
//!
//! - O painel informa a situacao (`mtec_auth`) na resposta do sinal enviado pelo programa; so vale
//!   a resposta do endereco do painel gravado no programa.
//! - Sem aprovacao o computador nao se registra no servidor, nao aceita e nao abre conexoes.
//! - Sem contato com o painel, a ultima aprovacao vale por `GRACE_SECS`.

use hbb_common::{config::Status, log};
use std::time::{SystemTime, UNIX_EPOCH};

pub const APPROVED: &str = "aprovado";
pub const PENDING: &str = "pendente";
pub const BLOCKED: &str = "bloqueado";
pub const NO_CONTACT: &str = "sem-contato";

/// Nome usado para perguntar a situacao ao servico (so leitura).
pub const IPC_NAME: &str = "mtec-auth";

const KEY_STATUS: &str = "mtec-auth";
const KEY_SEEN: &str = "mtec-auth-seen";
const DAY_SECS: u64 = 24 * 60 * 60;
const GRACE_SECS: u64 = 3 * DAY_SECS;
/// de quanto em quanto tempo a data do ultimo contato e regravada
const SEEN_STEP_SECS: u64 = 60 * 60;

fn now() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_secs())
        .unwrap_or(0)
}

fn seen() -> u64 {
    Status::get(KEY_SEEN).parse().unwrap_or(0)
}

/// Situacao deste computador. So tem valor no processo do servico (e no Android).
pub fn status() -> &'static str {
    match Status::get(KEY_STATUS).as_str() {
        APPROVED => {
            let (now, seen) = (now(), seen());
            // data no futuro (relogio atrasado) tambem nao vale
            if seen <= now + DAY_SECS && now.saturating_sub(seen) <= GRACE_SECS {
                APPROVED
            } else {
                NO_CONTACT
            }
        }
        BLOCKED => BLOCKED,
        _ => PENDING,
    }
}

pub fn is_authorized() -> bool {
    status() == APPROVED
}

/// Guarda a situacao informada pelo painel. Se mudou a permissao, o registro no servidor e refeito.
pub fn apply(value: &str) {
    if ![APPROVED, PENDING, BLOCKED].contains(&value) {
        return;
    }
    let before = is_authorized();
    let changed = Status::get(KEY_STATUS) != value;
    if value == APPROVED {
        let now = now();
        let seen = seen();
        if changed || now < seen || now - seen >= SEEN_STEP_SECS {
            Status::set(KEY_SEEN, now.to_string());
        }
    }
    Status::set(KEY_STATUS, value.to_owned());
    if before != is_authorized() {
        log::info!("platform authorization changed: {}", value);
        crate::rendezvous_mediator::RendezvousMediator::restart();
    }
}

/// Texto para o usuario quando a situacao nao permite conectar.
pub fn denied_message(status: &str) -> &'static str {
    match status {
        BLOCKED => "Este computador foi bloqueado na plataforma. Fale com o suporte.",
        NO_CONTACT => "Sem contato com a plataforma h\u{e1} mais de 3 dias. Verifique a internet.",
        PENDING => "Este computador ainda n\u{e3}o foi aprovado na plataforma. Pe\u{e7}a a aprova\u{e7}\u{e3}o ao suporte.",
        _ => "N\u{e3}o foi poss\u{ed}vel confirmar a aprova\u{e7}\u{e3}o. Verifique se o servi\u{e7}o do programa est\u{e1} iniciado.",
    }
}

/// Situacao vista por quem abre uma conexao. No computador, quem sabe e o servico.
pub async fn current_status() -> String {
    #[cfg(not(any(target_os = "android", target_os = "ios")))]
    {
        crate::ipc::get_mtec_auth().await
    }
    #[cfg(any(target_os = "android", target_os = "ios"))]
    {
        status().to_owned()
    }
}
