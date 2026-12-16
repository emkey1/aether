use "ring_a";

mod RingC {
    export fn stepC(n: Int) -> Int {
        if n <= 0 {
            ret 0;
        }
        ret RingA.stepA(n - 1) + 100;
    }
}
