mod ledger_tools {
    export type Log { n: Int; fn say(t: Text) -> Void { self.n = self.n + length(t); } fn get() -> Int { ret self.n; } }
}
