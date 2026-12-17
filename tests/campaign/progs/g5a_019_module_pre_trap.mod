mod Ledger {
    @pre amount > 0
    @pre amount <= balance
    export fn withdraw(balance: Int, amount: Int) -> Int {
        ret balance - amount;
    }
}
