mod Logger {
    export fn say(msg: Text) -> Void {
        fx { println("[log] ", msg); }
        ret;
    }

    export fn logAndGet(n: Int) -> Int {
        fx { println("[get] ", n); }
        ret n * 2;
    }

    export type Box {
        v: Int;

        fn show() -> Void {
            fx { println("[box] ", self.v); }
            ret;
        }
    }
}
