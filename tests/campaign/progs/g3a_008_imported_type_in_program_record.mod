mod Points {
    export type Pt {
        x: Int;
        y: Int;
    }

    export type Counter {
        n: Int = 5;
        step: Int = 2;
        label: Text = "c";

        fn tick() -> Void {
            self.n = self.n + self.step;
            ret;
        }
    }

    export fn mk(x: Int, y: Int) -> Pt {
        ret new Pt { x: x, y: y };
    }

    export fn nudge(p: Pt, d: Int) -> Void {
        p.x = p.x + d;
        ret;
    }

    export fn sumX(ps: Pt[]) -> Int {
        let t: Int = 0;
        loop p in ps {
            t = t + p.x;
        }
        ret t;
    }
}
