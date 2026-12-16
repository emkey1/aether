mod Vault {
    const Secret: Int = 42;

    export fn reveal() -> Int {
        ret Secret + 1;
    }
}
