use "inner";

mod Middle {
    export type Acc {
        total: Int;

        fn add(x: Int) -> Int {
            self.total = self.total + inc(x);
            ret self.total;
        }
    }

    export fn twiceInc(x: Int) -> Int {
        ret inc(inc(x));
    }

    export fn makeAcc() -> Acc {
        ret new Acc { total: Inner.Unit * 10 };
    }
}
