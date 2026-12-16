mod WideAcc {
    export type Acc {
        v: Int;

        fn mulBy(k: Int) -> Int {
            self.v = self.v * k;
            ret self.v;
        }
    }

    export fn start(v: Int) -> Acc {
        ret new Acc { v: v };
    }

    export fn minInt() -> Int {
        ret 1 << 63;
    }
}
