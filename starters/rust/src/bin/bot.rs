//! Contract 2 client stub: prints each message type and ends every step.
//!
//!     bot --host 127.0.0.1 --port 9100
//!
//! Send your orders before `end_step`, at most 5 messages per step.

use std::error::Error;
use std::io::{BufRead, BufReader, Write};
use std::net::TcpStream;

use serde_json::{json, Value};

fn main() -> Result<(), Box<dyn Error>> {
    let port: u16 = starter::argument("port")?.parse()?;
    let mut stream = TcpStream::connect((starter::argument("host")?.as_str(), port))?;
    stream.set_nodelay(true)?;
    for line in BufReader::new(stream.try_clone()?).lines() {
        let message: Value = serde_json::from_str(&line?)?;
        let kind = message["type"].as_str().unwrap_or("unknown");
        println!("{kind}");
        match kind {
            "step" => {
                let reply = json!({"type": "end_step", "n": message["n"]});
                stream.write_all(format!("{reply}\n").as_bytes())?;
            }
            "session_end" => break,
            _ => {}
        }
    }
    Ok(())
}
