// A module that hands two values out as a record: a tuple does not cross `use`.
mod OrderedSpan {
    export type OrderedPair {
        lo: Int;
        hi: Int;

        fn width() -> Int {
            ret self.hi - self.lo;
        }
    }

    export fn makeOrdered(a: Int, b: Int) -> OrderedPair {
        if a <= b {
            ret new OrderedPair { lo: a, hi: b };
        }
        ret new OrderedPair { lo: b, hi: a };
    }
}
