using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using HydrogenApp.Logic;
using ScottPlot;
using ScottPlot.TickGenerators;

namespace HydrogenApp.UI.Views;

internal static class HydrogenPlots
{
    private static readonly Color[] ColorsByState =
        [Color.FromHex("#087F78"), Color.FromHex("#355CB2"), Color.FromHex("#AD5528")];

    public static void Potentials(Plot plot, IReadOnlyList<StateRun> runs)
    {
        SetLabels(plot, "Эффективный потенциал", "r (a₀)", "U_eff (Eₕ)");
        double[] radii = Grid(0.15, 32);
        for (int l = 0; l <= 2; l++)
        {
            double[] values = radii.Select(radius => HydrogenReference.EffectivePotential(radius, l)).ToArray();
            var curve = plot.Add.Scatter(radii, values, ColorsByState[l]);
            curve.LegendText = $"l = {l}";
            curve.LineWidth = 2;
            curve.MarkerSize = 0;
        }

        foreach (var state in HydrogenReference.States.Where(state => state.L == 0))
        {
            var line = plot.Add.HorizontalLine(HydrogenReference.Energy(state), color: Color.FromHex("#748399"));
            line.LinePattern = LinePattern.Dashed;
            line.LegendText = $"E{state.N} · эталон";
        }
        bool first = true;
        foreach (var run in runs)
        {
            if (run.Comparison is { } result)
            {
                var line = plot.Add.HorizontalLine(result.Solution.Energy, color: Color.FromHex("#402B69"));
                if (first)
                {
                    line.LegendText = "Численные уровни";
                    first = false;
                }
            }
        }
        plot.Axes.SetLimits(0, 32, -0.65, 0.32);
        plot.ShowLegend(Alignment.UpperRight);
    }

    public static void Density(Plot plot, HydrogenState state, StateComparison? comparison)
    {
        SetLabels(plot, $"Радиальная плотность · {state.Name}", "r (a₀)", "P(r) (1/a₀)");
        double end = comparison?.Solution.Radius[^1] ?? (state.N * state.N * 6 + 4);
        double[] radii = Grid(0, end);
        double[] exact = radii.Select(radius => HydrogenReference.Density(state, radius)).ToArray();

        if (comparison is { } result)
        {
            var numeric = plot.Add.Scatter(result.Solution.Radius,
                result.Solution.Chi.Select(chi => chi * chi).ToArray(), ColorsByState[0]);
            numeric.LegendText = "Численное решение";
            numeric.LineWidth = 2.5f;
            numeric.MarkerSize = 0;
        }
        var reference = plot.Add.Scatter(radii, exact, ColorsByState[1]);
        reference.LegendText = "Аналитическое решение";
        reference.LineWidth = 2;
        reference.MarkerSize = 0;
        reference.LinePattern = LinePattern.Dashed;
        plot.Axes.AutoScale();
        plot.ShowLegend(Alignment.UpperRight);
    }

    public static void Convergence(Plot plot, IReadOnlyList<ConvergencePoint> points, bool byStep)
    {
        SetLabels(plot, byStep ? "Ошибка по шагу · Rₘₐₓ = 70" : "Ошибка по границе · h = 0.005",
            byStep ? "h (a₀), лог. шкала" : "Rₘₐₓ (a₀)", "|ΔE| (Eₕ), лог. шкала");

        plot.Axes.Left.TickGenerator = LogTicks();
        if (byStep)
        {
            plot.Axes.Bottom.TickGenerator = LogTicks();
        }

        int index = 0;
        bool hasPoints = false;
        foreach (var state in points.GroupBy(point => point.State))
        {
            var ordered = state.OrderBy(point => point.Parameter).ToArray();
            if (ordered.Any(point => point.EnergyError > 0))
            {
                double[] x = ordered.Select(point => byStep ? Math.Log10(point.Parameter) : point.Parameter).ToArray();
                double[] y = ordered.Select(point => point.EnergyError is > 0 and double error
                    ? Math.Log10(error) : double.NaN).ToArray();
                var curve = plot.Add.Scatter(x, y, ColorsByState[index]);
                curve.LineWidth = 2;
                curve.MarkerSize = 5;
                curve.LegendText = state.Key.Name;
                hasPoints = true;
            }
            index++;
        }

        if (hasPoints)
        {
            plot.Axes.AutoScale();
            plot.ShowLegend(byStep ? Alignment.UpperLeft : Alignment.UpperRight);
        }
        else
        {
            plot.Axes.SetLimits(byStep ? -3 : 15, byStep ? -1 : 80, -10, -1);
        }
    }

    public static int Export(string directory, IReadOnlyList<StateRun> runs, ConvergenceResult? convergence)
    {
        Directory.CreateDirectory(directory);
        Save("potentials", plot => Potentials(plot, runs));
        foreach (var state in HydrogenReference.States)
        {
            var comparison = runs.FirstOrDefault(run => run.State == state)?.Comparison;
            Save($"density-{state.Name}", plot => Density(plot, state, comparison));
        }

        int exported = 1 + HydrogenReference.States.Count;
        if (convergence?.ByStep.Any(point => point.EnergyError > 0) == true)
        {
            Save("convergence-step", plot => Convergence(plot, convergence.ByStep, byStep: true));
            exported++;
        }
        if (convergence?.ByBoundary.Any(point => point.EnergyError > 0) == true)
        {
            Save("convergence-boundary", plot => Convergence(plot, convergence.ByBoundary, byStep: false));
            exported++;
        }
        return exported;

        void Save(string name, Action<Plot> draw)
        {
            using var plot = new Plot();
            draw(plot);
            plot.ScaleFactor = 2;
            plot.SavePng(Path.Combine(directory, name + ".png"), 2400, 1500);
        }
    }

    private static void SetLabels(Plot plot, string title, string x, string y)
    {
        plot.Clear();
        plot.HideLegend();
        plot.Title(title);
        plot.XLabel(x);
        plot.YLabel(y);
        plot.Axes.Title.Label.FontSize = 16;
    }

    private static NumericAutomatic LogTicks() => new()
    {
        LabelFormatter = value => Math.Pow(10, value).ToString("0.#E+0"),
    };

    private static double[] Grid(double start, double end) =>
        Enumerable.Range(0, 1201).Select(index => start + (end - start) * index / 1200).ToArray();
}
