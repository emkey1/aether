use "base";

mod Right {
    export fn scaleRight(p: Pt, k: Int) -> Pt {
        ret mk(p.x * k, p.y * k + Base.Bump);
    }
}
