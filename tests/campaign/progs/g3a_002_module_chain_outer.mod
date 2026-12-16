use "middle";

mod Outer {
    export fn run(n: Int) -> Int {
        let acc: Acc = makeAcc();
        let last: Int = 0;
        loop i in 0..n {
            last = acc.add(i);
        }
        ret last + twiceInc(n);
    }

    export fn label(n: Int) -> Text {
        ret "run(" + int_to_text(n) + ")=" + int_to_text(run(n));
    }
}
