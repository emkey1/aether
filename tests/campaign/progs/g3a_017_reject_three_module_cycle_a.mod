use "ring_b";

mod RingA {
    export fn stepA(n: Int) -> Int {
        if n <= 0 {
            ret 0;
        }
        ret stepB(n - 1) + 1;
    }
}
