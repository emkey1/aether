mod Ledger {
    export const Cap: Int = 100;

    export type Account {
        name: Text;
        balance: Int = 0;
        history: Int[] = [];

        @pre amount > 0
        @pre self.balance + amount <= Cap
        @post result == self.balance && self.balance <= Cap
        fn deposit(amount: Int) -> Int {
            self.balance = self.balance + amount;
            self.history = self.history + [amount];
            ret self.balance;
        }

        @pre amount > 0 && amount <= self.balance
        @post result >= 0
        fn withdraw(amount: Int) -> Int {
            self.balance = self.balance - amount;
            self.history = self.history + [0 - amount];
            ret self.balance;
        }

        @post all h in self.history: h != 0
        @post result == length(self.history)
        fn moves() -> Int {
            ret length(self.history);
        }

        @pre length(self.history) > 0
        @post all h in self.history: h >= result
        fn lowest() -> Int {
            ret min_of(self.history);
        }

        @pre length(self.history) > 0
        @post any h in self.history: h == result
        fn highest() -> Int {
            ret max_of(self.history);
        }
    }

    export fn open(name: Text) -> Account {
        ret new Account { name: name };
    }
}
