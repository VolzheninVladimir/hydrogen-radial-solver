namespace HydrogenApp.Logic;

public sealed record HydrogenState(string Name, int N, int L)
{
    public int ExpectedNodes => N - L - 1;
}

public static class HydrogenReference
{
    public const double HartreeToEv = 27.211386245981;

    public static IReadOnlyList<HydrogenState> States { get; } = Array.AsReadOnly(
        new HydrogenState[] { new("1s", 1, 0), new("2s", 2, 0), new("2p", 2, 1),
            new("3s", 3, 0), new("3p", 3, 1), new("3d", 3, 2) });

    public static double Energy(HydrogenState state) => -0.5 / state.N / state.N;

    public static double EffectivePotential(double r, int l) =>
        -1 / r + (double)l * (l + 1) / (2 * r * r);

    public static double Chi(HydrogenState state, double r)
    {
        // Reduced radial function χ = rR, with r in Bohr radii.
        double polynomial = (state.N, state.L) switch
        {
            (1, 0) => 2 * r,
            (2, 0) => r * (1 - r / 2) / Math.Sqrt(2),
            (2, 1) => r * r / (2 * Math.Sqrt(6)),
            (3, 0) => 2 * r * (1 - 2 * r / 3 + 2 * r * r / 27) / (3 * Math.Sqrt(3)),
            (3, 1) => 8 * r * r * (1 - r / 6) / (27 * Math.Sqrt(6)),
            (3, 2) => 4 * r * r * r / (81 * Math.Sqrt(30)),
            _ => throw new ArgumentOutOfRangeException(nameof(state)),
        };
        return polynomial * Math.Exp(-r / state.N);
    }

    public static double Density(HydrogenState state, double r)
    {
        double chi = Chi(state, r);
        return chi * chi;
    }
}
