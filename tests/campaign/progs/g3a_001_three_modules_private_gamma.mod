mod Gamma {
    export const GammaBase: Int = 300;
    const Step: Int = 7;

    fn helper(x: Int) -> Int {
        ret x - Step;
    }

    export fn gammaScore(x: Int) -> Int {
        ret helper(x) * helper(x) + GammaBase;
    }
}
