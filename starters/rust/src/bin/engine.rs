//! Contract 2 server stub: answers every order and cancel with "not_implemented".
//!
//!     engine --port 9000
//!
//! Replace `Engine::handle` with your own matching engine. Each connection has a
//! reader thread, and all of them feed one channel, so messages are answered one
//! at a time in the order they arrive.

use std::collections::BTreeMap;
use std::error::Error;
use std::io::{BufRead, BufReader, Write};
use std::net::{TcpListener, TcpStream};
use std::sync::mpsc::{channel, Sender};
use std::thread;

use serde_json::{json, Value};

const MAX_LINE_BYTES: usize = 4096;

struct Engine {
    seq: u64,
}

impl Engine {
    fn book_update(&self) -> Value {
        json!({"type": "book_update", "seq": self.seq, "bids": [], "asks": [], "last_trade": null})
    }

    /// The answer to the sender (none for a reset) and the book_update for everyone.
    fn handle(&mut self, line: &[u8]) -> (Option<Value>, Value) {
        let message: Value = if line.len() <= MAX_LINE_BYTES {
            serde_json::from_slice(line).unwrap_or(Value::Null)
        } else {
            Value::Null
        };
        let tick = message.get("tick").map_or(Some(1), Value::as_i64);
        let client_id = message["client_id"].as_str().filter(|id| (1..=32).contains(&id.chars().count()));
        let order_id = Some(&message["order_id"]).filter(|id| id.is_i64() || id.is_u64());
        let answer = match (message["type"].as_str(), client_id, order_id) {
            (Some("reset"), _, _) if matches!(tick, Some(1 | 5 | 10)) => {
                self.seq = 0;
                return (None, self.book_update());
            }
            (Some("new_order"), Some(id), _) => json!({"type": "ack", "for": "new_order", "client_id": id,
                "status": "rejected", "reason": "not_implemented"}),
            (Some("cancel"), _, Some(id)) => json!({"type": "ack", "for": "cancel", "order_id": id,
                "status": "rejected", "reason": "not_implemented"}),
            _ => json!({"type": "error", "reason": "malformed"}),
        };
        self.seq += 1;
        (Some(answer), self.book_update())
    }
}

enum Event {
    Joined(TcpStream),
    Line(Vec<u8>),
    Left,
}

fn read_lines(id: u64, stream: TcpStream, events: Sender<(u64, Event)>) {
    let mut reader = BufReader::new(stream);
    let mut line = Vec::new();
    while matches!(reader.read_until(b'\n', &mut line), Ok(n) if n > 0) && line.ends_with(b"\n") {
        if events.send((id, Event::Line(std::mem::take(&mut line)))).is_err() {
            return;
        }
    }
    let _ = events.send((id, Event::Left));
}

fn send(stream: &mut TcpStream, message: &Value) {
    // An error means the client has gone; its reader thread reports that.
    let _ = stream.write_all(format!("{message}\n").as_bytes());
}

fn main() -> Result<(), Box<dyn Error>> {
    let port: u16 = starter::argument("port")?.parse()?;
    let listener = TcpListener::bind(("127.0.0.1", port))?;
    let (sender, events) = channel();
    thread::spawn(move || {
        for (id, stream) in listener.incoming().flatten().enumerate() {
            let id = id as u64;
            let _ = stream.set_nodelay(true);
            let Ok(writer) = stream.try_clone() else { continue };
            if sender.send((id, Event::Joined(writer))).is_err() {
                return;
            }
            let events = sender.clone();
            thread::spawn(move || read_lines(id, stream, events));
        }
    });

    let mut engine = Engine { seq: 0 };
    let mut clients: BTreeMap<u64, TcpStream> = BTreeMap::new();
    for (id, event) in events {
        match event {
            Event::Joined(stream) => {
                clients.insert(id, stream);
            }
            Event::Left => {
                clients.remove(&id);
            }
            Event::Line(line) => {
                let (answer, update) = engine.handle(&line);
                if let (Some(answer), Some(client)) = (answer, clients.get_mut(&id)) {
                    send(client, &answer);
                }
                for client in clients.values_mut() {
                    send(client, &update);
                }
            }
        }
    }
    Ok(())
}
