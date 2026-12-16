mod SpanEnds {
    export fn spanEnds(a: Int, b: Int) -> (Int, Int) {
        if a <= b {
            ret (a, b);
        }
        ret (b, a);
    }
}
