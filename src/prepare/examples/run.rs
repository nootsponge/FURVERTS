fn main() {
    let a: Vec<String> = std::env::args().collect();
    if let Err(e) = furverts_prepare::prepare(a[1].as_ref(), a[2].as_ref()) { eprintln!("{e}"); std::process::exit(1); }
}
