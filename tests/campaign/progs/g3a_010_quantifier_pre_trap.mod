mod GuardedSum {
    @pure
    @pre all x in xs: x >= 0
    export fn sumNonNeg(xs: Int[]) -> Int {
        let t: Int = 0;
        loop x in xs {
            t = t + x;
        }
        ret t;
    }
}
