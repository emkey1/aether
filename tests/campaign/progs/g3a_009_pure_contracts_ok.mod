mod Checks {
    @pure
    @pre n >= 0
    @post result >= 1
    export fn fact(n: Int) -> Int {
        if n <= 1 {
            ret 1;
        }
        ret n * fact(n - 1);
    }

    @pure
    @pre all x in xs: x >= 0
    @post result >= 0
    export fn total(xs: Int[]) -> Int {
        let t: Int = 0;
        loop x in xs {
            t = t + x;
        }
        ret t;
    }

    @pure
    @pre length(xs) > 0
    export fn first(xs: Int[]) -> Int {
        ret xs[0];
    }

    export type Gauge {
        v: Int;

        @pre self.v >= 0
        @post result <= 100
        fn pct() -> Int {
            if self.v > 100 {
                ret 100;
            }
            ret self.v;
        }
    }
}
