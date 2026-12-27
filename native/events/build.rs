fn main() {
    println!("cargo:rerun-if-changed=src/sse.cpp");
    cc::Build::new()
        .cpp(true)
        .std("c++17")
        .flag_if_supported("-fno-exceptions")
        .flag_if_supported("-fno-rtti")
        .file("src/sse.cpp")
        .compile("stream");
}
