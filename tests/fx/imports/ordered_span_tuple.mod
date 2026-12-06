mod OrderedSpanTuple {
    export fn orderedTuple(a: Int, b: Int) -> (Int, Int) {
        if a <= b {
            ret (a, b);
        }
        ret (b, a);
    }
}
