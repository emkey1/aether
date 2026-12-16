mod Beta {
    export const BetaBase: Int = 20;
    const Step: Int = -4;

    fn helper(x: Int) -> Int {
        ret x * Step;
    }

    export fn betaScore(x: Int) -> Int {
        ret helper(x) + BetaBase;
    }
}
