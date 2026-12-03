mod stops_inside {
    export type Cell { v: Int; fn cut(d: Int) -> Int { ret self.v div d; } }
    export fn at(m: Map[Text, Int], k: Text) -> Int {
        ret m[k];
    }
    export fn far(xs: Int[], i: Int) -> Int { ret near(xs, i); }
    fn near(xs: Int[], i: Int) -> Int {
        ret xs[i];
    }
}
