use "ledger_tools";
mod bank_tools {
    export type Acc { bal: Int; fn add(v: Int) -> Void { self.bal = self.bal + v; } }
    export fn pay(a: Acc, v: Int, lg: Log) -> Int { a.add(v); lg.say("abc"); ret a.bal * 10 + lg.get(); }
}
