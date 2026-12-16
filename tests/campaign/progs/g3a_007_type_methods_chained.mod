mod Vectors {
    export type Vec {
        x: Int;
        y: Int;

        fn add(o: Vec) -> Vec {
            ret new Vec { x: self.x + o.x, y: self.y + o.y };
        }

        fn scale(k: Int) -> Vec {
            ret new Vec { x: self.x * k, y: self.y * k };
        }

        fn dot(o: Vec) -> Int {
            ret self.x * o.x + self.y * o.y;
        }

        fn len2() -> Int {
            ret self.dot(self);
        }

        fn show() -> Text {
            ret "(" + int_to_text(self.x) + "," + int_to_text(self.y) + ")";
        }

        fn moveBy(dx: Int) -> Void {
            self.x = self.x + dx;
            ret;
        }
    }

    export fn vec(x: Int, y: Int) -> Vec {
        ret new Vec { x: x, y: y };
    }
}
