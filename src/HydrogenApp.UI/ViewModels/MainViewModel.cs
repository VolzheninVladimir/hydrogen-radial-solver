using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Threading.Tasks;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using HydrogenApp.Logic;

namespace HydrogenApp.UI.ViewModels;

public partial class MainViewModel : ViewModelBase
{
    private readonly HydrogenExperiments experiments = new(HydrogenCoreClient.Solve);

    [ObservableProperty] private string step = "0.005";
    [ObservableProperty] private string minimumRadius = "0.0001";
    [ObservableProperty] private string maximumRadius = "60";
    [ObservableProperty] private string tolerance = "1e-10";
    [ObservableProperty] private HydrogenState selectedState = HydrogenReference.States[0];

    [ObservableProperty]
    [NotifyCanExecuteChangedFor(nameof(SolveCommand))]
    [NotifyCanExecuteChangedFor(nameof(RunConvergenceCommand))]
    private bool isBusy;

    [ObservableProperty] private string resultStatus = "В таблице показаны аналитические значения.";
    [ObservableProperty] private string convergenceStatus = "3s и 3d · по шагу при Rₘₐₓ = 70 · по границе при h = 0.005.";
    [ObservableProperty] private string exportStatus = "";
    [ObservableProperty] private IReadOnlyList<StateRow> rows = ReferenceRows();
    [ObservableProperty] private string splitting = "Численное расщепление —";
    [ObservableProperty] private IReadOnlyList<StateRun> runs = Array.Empty<StateRun>();
    [ObservableProperty] private ConvergenceResult? convergence;

    public MainViewModel()
    {
        try
        {
            int response = HydrogenCoreClient.Ping();
            SolverAvailable = response == 42 && HydrogenCoreClient.HasSolverExports();
            CoreStatus = response != 42
                ? $"core_ping вернул {response}. Ожидалось 42."
                : SolverAvailable
                    ? "Ядро подключено · встречная пристрелка и дихотомия"
                    : "Аналитический режим · core_ping = 42 · численный API отсутствует в DLL";
        }
        catch (Exception exception) when (IsInteropError(exception))
        {
            CoreStatus = "Аналитический режим · для расчёта соберите решение в конфигурации x64.";
        }
    }

    public string CoreStatus { get; }
    public bool SolverAvailable { get; }
    public IReadOnlyList<HydrogenState> States => HydrogenReference.States;

    [RelayCommand(CanExecute = nameof(CanRun))]
    private async Task SolveAsync()
    {
        try
        {
            var settings = new SolverSettings(ParseNumber(Step, "h"), ParseNumber(MinimumRadius, "rₘᵢₙ"),
                ParseNumber(MaximumRadius, "Rₘₐₓ"), ParseNumber(Tolerance, "точность"));
            settings.Validate();

            IsBusy = true;
            ExportStatus = "";
            ResultStatus = "Расчёт шести состояний…";
            Runs = await Task.Run(() => experiments.RunStates(settings));
            Rows = Runs.Select(run => new StateRow(run.State, run.Comparison, run.Error)).ToArray();

            var comparisons = Runs.Where(run => run.Comparison is not null).Select(run => run.Comparison!).ToArray();
            Splitting = $"Расщепление 2s/2p  {Energy(HydrogenExperiments.EnergySplitting(comparisons, 2))}" +
                $"   ·   3s/3p/3d  {Energy(HydrogenExperiments.EnergySplitting(comparisons, 3))}";
            ResultStatus = $"{comparisons.Length} из {States.Count} состояний · h = {settings.Step:G} · " +
                $"rₘᵢₙ = {settings.RMin:G} · Rₘₐₓ = {settings.RMax:G} · ε = {settings.Tolerance:G}";
        }
        catch (ArgumentException exception)
        {
            ResultStatus = Runs.Count == 0 ? exception.Message : $"{exception.Message} Показан предыдущий расчёт.";
        }
        catch (Exception exception) when (exception is SolverException || IsInteropError(exception))
        {
            Runs = Array.Empty<StateRun>();
            Rows = ReferenceRows();
            Splitting = "Численное расщепление —";
            ResultStatus = exception.Message;
        }
        finally
        {
            IsBusy = false;
        }
    }

    [RelayCommand(CanExecute = nameof(CanRun))]
    private async Task RunConvergenceAsync()
    {
        IsBusy = true;
        ExportStatus = "";
        ConvergenceStatus = "Выполняются серии для 3s и 3d…";
        try
        {
            Convergence = await Task.Run(experiments.RunConvergence);
            var skipped = Convergence.ByStep.Concat(Convergence.ByBoundary)
                .Count(point => point.EnergyError is null or 0);
            var byState = Convergence.ByStep.GroupBy(point => point.State)
                .Select(points => $"{points.Key.Name} · p ≈ {Number(HydrogenExperiments.EstimateOrder(points), "0.00")}");
            var details = Convergence.ByBoundary.Where(point => point.Parameter is 15 or 80)
                .Select(point => $"{point.State.Name} при Rₘₐₓ = {point.Parameter:G} · {Energy(point.EnergyShift, "+0.00E+00;-0.00E+00;0")}");
            var failures = DescribeFailures(Convergence.ByStep, "h")
                .Concat(DescribeFailures(Convergence.ByBoundary, "Rₘₐₓ"));
            ConvergenceStatus = $"Порядок по точкам с |ΔE| > {SolverSettings.Default.Tolerance:G} Eₕ · {string.Join("   /   ", byState)}.\n" +
                $"Сдвиг Eчисл − Eэт · {string.Join("   /   ", details)}." +
                (skipped > 0 ? $"\nТочек без положительной ошибки: {skipped}. Нули и сбои пропущены на логарифмических графиках." : "") +
                string.Concat(failures.Select(detail => $"\n{detail}"));
        }
        catch (Exception exception) when (exception is SolverException || IsInteropError(exception))
        {
            Convergence = null;
            ConvergenceStatus = exception.Message;
        }
        finally
        {
            IsBusy = false;
        }
    }

    private bool CanRun() => SolverAvailable && !IsBusy;

    private static bool IsInteropError(Exception exception) =>
        exception is DllNotFoundException or EntryPointNotFoundException or BadImageFormatException;

    private static IReadOnlyList<StateRow> ReferenceRows() =>
        HydrogenReference.States.Select(state => new StateRow(state, null, null)).ToArray();

    private static double ParseNumber(string? text, string name)
    {
        if (double.TryParse(text?.Replace(',', '.'), NumberStyles.Float, CultureInfo.InvariantCulture, out double value))
        {
            return value;
        }
        throw new ArgumentException($"Введите число для «{name}».");
    }

    private static IEnumerable<string> DescribeFailures(IEnumerable<ConvergencePoint> points, string parameter) =>
        points.Where(point => point.Error is not null)
            .Select(point => $"{point.State.Name}, {parameter} = {point.Parameter:G}. {point.Error}");

    private static string Number(double? value, string format) => value?.ToString(format) ?? "—";
    private static string Energy(double? value, string format = "0.00E+00") =>
        value is double energy ? $"{energy.ToString(format)} Eₕ" : "—";
    private static string Scientific(double? value) => Number(value, "0.00E+00");

    public sealed record StateRow(HydrogenState State, StateComparison? Comparison, string? Error)
    {
        public string Name => State.Name;
        public string ExactHartree => Number(HydrogenReference.Energy(State), "0.00000000000");
        public string ExactEv => Number(HydrogenReference.Energy(State) * HydrogenReference.HartreeToEv, "0.000000");
        public string NumericHartree => Number(Comparison?.Solution.Energy, "0.00000000000");
        public string NumericEv => Number(Comparison?.Solution.Energy * HydrogenReference.HartreeToEv, "0.000000");
        public string AbsoluteHartree => Scientific(Comparison?.EnergyError);
        public string AbsoluteEv => Scientific(Comparison?.EnergyError * HydrogenReference.HartreeToEv);
        public string Relative => Scientific(Comparison?.RelativePercent);
        public string DensityError => Scientific(Comparison?.MaxDensityError);
        public string NodeCount => $"{Comparison?.Nodes.ToString() ?? "—"} / {State.ExpectedNodes}";
    }
}
