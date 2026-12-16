use "ring_c";

mod RingB {
    export fn stepB(n: Int) -> Int {
        if n <= 0 {
            ret 0;
        }
        ret stepC(n - 1) + 10;
    }
}
