// A module whose types' methods all carry annotations.
mod AnnotatedBag {
    export type Span {
        lo: Int = 0;
        hi: Int = 0;

        @pre self.lo <= self.hi
        @post result >= 0
        @pure
        fn width() -> Int {
            ret self.hi - self.lo;
        }

        @pre pad >= 0
        fn grow(pad: Int) -> Span {
            ret new Span { lo: self.lo - pad, hi: self.hi + pad };
        }
    }

    export type Bag {
        owner: Text = "";
        score: Int = 0;
        vals: Int[] = [];

        @pure
        fn valsCopy() -> Int[] {
            ret self.vals;
        }
    }

    export fn makeSpan(a: Int, b: Int) -> Span {
        ret new Span { lo: a, hi: b };
    }
}
