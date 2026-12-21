namespace HydrogenApp.Logic;

public sealed record StateComparison(HydrogenState State, RadialSolution Solution,
    double EnergyError, double RelativePercent, double MaxDensityError, int Nodes);

public sealed record StateRun(HydrogenState State, StateComparison? Comparison, string? Error);

public sealed record ConvergencePoint(HydrogenState State, double Parameter, double? EnergyShift, string? Error)
{
    public double? EnergyError => EnergyShift is double shift ? Math.Abs(shift) : null;
}

public sealed record ConvergenceResult(IReadOnlyList<ConvergencePoint> ByStep, IReadOnlyList<ConvergencePoint> ByBoundary);

public sealed class HydrogenExperiments(Func<HydrogenState, SolverSettings, RadialSolution> solve)
{
    public static StateComparison Compare(HydrogenState state, RadialSolution solution)
    {
        double exactEnergy = HydrogenReference.Energy(state);
        double error = Math.Abs(solution.Energy - exactEnergy);
        double maxDensityError = 0;
        for (int i = 0; i < solution.Radius.Length; i++)
        {
            double exactDensity = HydrogenReference.Density(state, solution.Radius[i]);
            double numericDensity = solution.Chi[i] * solution.Chi[i];
            maxDensityError = Math.Max(maxDensityError, Math.Abs(numericDensity - exactDensity));
        }

        return new(state, solution, error, 100 * error / Math.Abs(exactEnergy),
            maxDensityError, CountNodes(solution.Chi));
    }

    public static int CountNodes(IEnumerable<double> chi)
    {
        int previousSign = 0;
        int nodes = 0;
        foreach (double value in chi)
        {
            if (value == 0)
            {
                continue;
            }
            int sign = Math.Sign(value);
            if (previousSign != 0 && sign != previousSign)
            {
                nodes++;
            }
            previousSign = sign;
        }
        return nodes;
    }

    public static double? EnergySplitting(IEnumerable<StateComparison> comparisons, int n)
    {
        var energies = comparisons.Where(result => result.State.N == n)
            .Select(result => result.Solution.Energy).ToArray();
        return energies.Length == n ? energies.Max() - energies.Min() : null;
    }

    public IReadOnlyList<StateRun> RunStates(SolverSettings settings)
    {
        settings.Validate();
        CheckForStub();
        return HydrogenReference.States.Select(state => RunState(state, settings)).ToArray();
    }

    public ConvergenceResult RunConvergence()
    {
        CheckForStub();
        double[] steps = [0.1, 0.05, 0.02, 0.01, 0.005, 0.002];
        double[] boundaries = [15, 20, 25, 30, 40, 50, 60, 80];
        var states = HydrogenReference.States.Where(state => state.Name is "3s" or "3d");
        var settings = SolverSettings.Default;

        return new(
            RunSeries(states, steps, step => settings with { Step = step, RMax = 70 }),
            RunSeries(states, boundaries, boundary => settings with { RMax = boundary }));
    }

    public static double? EstimateOrder(IEnumerable<ConvergencePoint> series)
    {
        var points = series.Where(point => point.EnergyError > 0)
            .Select(point => (X: Math.Log10(point.Parameter), Y: Math.Log10(point.EnergyError!.Value)))
            .ToArray();
        if (points.Length < 2)
        {
            return null;
        }

        double meanX = points.Average(point => point.X);
        double meanY = points.Average(point => point.Y);
        double spread = points.Sum(point => Math.Pow(point.X - meanX, 2));
        return spread > 0
            ? points.Sum(point => (point.X - meanX) * (point.Y - meanY)) / spread
            : null;
    }

    private StateRun RunState(HydrogenState state, SolverSettings settings)
    {
        try
        {
            var comparison = Compare(state, solve(state, settings));
            if (comparison.Nodes != state.ExpectedNodes)
            {
                return new(state, null, $"Число узлов {comparison.Nodes}, ожидалось {state.ExpectedNodes}.");
            }
            return new(state, comparison, null);
        }
        catch (SolverException exception)
        {
            return new(state, null, exception.Message);
        }
    }

    private ConvergencePoint[] RunSeries(IEnumerable<HydrogenState> states,
        IEnumerable<double> parameters, Func<double, SolverSettings> settingsFor)
    {
        return (from state in states
                from parameter in parameters
                let run = RunState(state, settingsFor(parameter))
                let shift = run.Comparison?.Solution.Energy - HydrogenReference.Energy(state)
                select new ConvergencePoint(state, parameter, shift, run.Error)).ToArray();
    }

    private void CheckForStub()
    {
        var state = HydrogenReference.States[1];
        RadialSolution solution;
        try
        {
            solution = solve(state, SolverSettings.Default);
        }
        catch (SolverException)
        {
            // A failed probe does not establish that the API is a stub.
            return;
        }

        // The published API stub returns 2r exp(-r/n) at every grid point, even for 2s.
        if (solution.Energy == HydrogenReference.Energy(state) &&
            solution.Radius.Zip(solution.Chi).All(point =>
            {
                double stubChi = 2 * point.First * Math.Exp(-point.First / state.N);
                return Math.Abs(point.Second - stubChi) <= Math.Abs(stubChi) * 1e-12;
            }))
        {
            throw new SolverException("В DLL численная заглушка. Для расчёта нужна версия ядра с пристрелкой и нормировкой.");
        }
    }
}
