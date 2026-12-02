mod lib {
    export type Plain {
        t: Text = ""; // a name; of { it }
        n: Int = 0;
        xs: Int[] = [];
    }

    export type Meth {
        t: Text = "};{ fn x";

        fn dbl(self) -> Int {
            ret self.n * 2;
        }

        n: Int = 0;
    }
}
