mod stack {
    export type Stack {
        xs: Int[];
        fn push(v: Int) -> Void { self.xs = self.xs + [v]; }
        fn pop() -> Int { let v: Int = self.xs[length(self.xs) - 1]; self.xs = self.xs[..length(self.xs) - 1]; ret v; }
        fn size() -> Int { ret length(self.xs); }
    }
    export fn make() -> Stack { ret new Stack { xs: [] }; }
}
