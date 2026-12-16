mod Workers {
    export type Row {
        total: Int;
        id: Int;
    }

    export fn tally(out: Row, n: Int) -> Void {
        let acc: Int = 0;
        loop i in 0..n {
            acc = acc + i;
        }
        out.total = acc;
        ret;
    }

    export fn work(r: Row, i: Int, scale: Int) -> Void {
        r.id = i;
        r.total = i * scale;
        fx { println("worker ", i); }
        ret;
    }
}
