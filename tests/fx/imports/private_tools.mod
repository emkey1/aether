mod PrivateTools {
    export fn total(n: Int) -> Int {
        ret helperSecret(n) + 1;
    }

    fn helperSecret(n: Int) -> Int {
        ret n * 2;
    }
}
