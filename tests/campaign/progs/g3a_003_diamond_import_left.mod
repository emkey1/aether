use "base";

fx { println("init left ", Bump); }

mod Left {
    export fn shiftLeft(p: Pt) -> Pt {
        ret mk(p.x - Bump, p.y);
    }
}
