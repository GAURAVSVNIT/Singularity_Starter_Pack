//! Shared by the three programs.

/// The value after `--name` on the command line.
pub fn argument(name: &str) -> Result<String, String> {
    let flag = format!("--{name}");
    let mut args = std::env::args().skip_while(|arg| *arg != flag);
    args.next();
    args.next().ok_or(format!("missing {flag}"))
}
