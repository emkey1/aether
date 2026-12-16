mod Stamp {
    export fn canTime() -> Bool {
        ret has_builtin("clock", "clock_ms");
    }

    export fn elapsedSince(t0: Int) -> Int {
        let now: Int = 0;
        fx { now = clock_ms(); }
        ret now - t0;
    }
}
