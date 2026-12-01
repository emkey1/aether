mod BuiltinNamedTools {
    export fn clamp(x: Int) -> Int { ret x + 1; }
    export fn pairOf(n: Int) -> (Int, Int) {
        ret (n, n * 2);
    }
    export fn sumOf(n: Int) -> Int {
        let (a, b) = pairOf(n);
        ret a + b;
    }
}
