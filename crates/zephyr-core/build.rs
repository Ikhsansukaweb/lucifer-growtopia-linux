fn main() {
    println!("cargo:rerun-if-changed=../../enet/enet.h");
    println!("cargo:rerun-if-changed=../../enet/enet.cpp");

    cc::Build::new()
        .cpp(true)
        .define("ENET_IMPLEMENTATION", None)
        .file("../../enet/enet.cpp")
        .flag("-w") // suppress legacy warnings
        .compile("enet_native");
}
