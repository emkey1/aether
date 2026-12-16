mod SpansM {
    export type Span {
        lo: Int;
        hi: Int;

        fn ends() -> (Int, Int) {
            ret (self.lo, self.hi);
        }

        fn width() -> Int {
            let (a, b) = self.ends();
            ret b - a;
        }
    }

    export fn span(a: Int, b: Int) -> Span {
        ret new Span { lo: a, hi: b };
    }
}
