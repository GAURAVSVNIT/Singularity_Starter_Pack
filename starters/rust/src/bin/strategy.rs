//! Contract 1 stub: reads prices.csv and writes a valid weights.csv of zeros.
//!
//!     strategy --data prices.csv --out weights.csv
//!
//! Replace the zeros with your own strategy.

use std::error::Error;
use std::fs;

fn main() -> Result<(), Box<dyn Error>> {
    let prices = fs::read_to_string(starter::argument("data")?)?;
    let mut weights = String::from("date,ticker,weight\n");
    // Skipping the header also skips the byte-order mark Excel adds; `lines` drops any '\r'.
    for line in prices.lines().skip(1).filter(|line| !line.is_empty()) {
        // Columns: date,ticker,open,high,low,close,volume
        let mut fields = line.split(',');
        let date = fields.next().unwrap_or_default();
        let ticker = fields.next().ok_or(format!("bad row: {line}"))?;
        weights += &format!("{date},{ticker},0\n");
    }
    fs::write(starter::argument("out")?, weights)?;
    Ok(())
}
