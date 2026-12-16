mod Base {
    export const Bump: Int = 5;

    export type Pt {
        x: Int;
        y: Int;

        fn sum() -> Int {
            ret self.x + self.y;
        }
    }

    export fn mk(x: Int, y: Int) -> Pt {
        ret new Pt { x: x, y: y };
    }
}

fx { println("init base"); }
