mod BagOps {
    export fn pushTwice(xs: Int[], v: Int) -> Void {
        xs = xs + [v];
        xs = xs + [v];
        ret;
    }
}
