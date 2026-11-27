//! Zephyr LoginGate — queues logins across bot fleet to avoid rate limits

use std::sync::Arc;
use std::time::{Duration, Instant};
use tokio::sync::Mutex;

pub struct LoginGate {
    last_login: Arc<Mutex<Instant>>,
    delay_between_logins: Duration,
}

impl LoginGate {
    pub fn new(delay_seconds: u64) -> Self {
        Self {
            last_login: Arc::new(Mutex::new(Instant::now() - Duration::from_secs(60))),
            delay_between_logins: Duration::from_secs(delay_seconds),
        }
    }

    pub async fn wait_for_turn(&self) {
        let mut last = self.last_login.lock().await;
        let now = Instant::now();
        let elapsed = now.duration_since(*last);

        if elapsed < self.delay_between_logins {
            let wait = self.delay_between_logins - elapsed;
            tokio::time::sleep(wait).await;
        }

        *last = Instant::now();
    }
}
