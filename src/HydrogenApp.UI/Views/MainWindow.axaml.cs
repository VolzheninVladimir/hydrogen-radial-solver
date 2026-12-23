using System;
using System.ComponentModel;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.Platform.Storage;
using HydrogenApp.UI.ViewModels;

namespace HydrogenApp.UI.Views;

public partial class MainWindow : Window
{
    public MainWindow()
    {
        InitializeComponent();
        ExportFolderInput.Text = DefaultExportFolder();
        DataContextChanged += OnDataContextChanged;
        Closed += (_, _) => DetachViewModel();
    }

    private MainViewModel? viewModel;

    private async void OnAboutClicked(object? sender, RoutedEventArgs args)
    {
        var version = typeof(MainWindow).Assembly.GetName().Version?.ToString(3);
        var dialog = new Window
        {
            Title = "О программе",
            WindowStartupLocation = WindowStartupLocation.CenterOwner,
            CanResize = false,
            Width = 430,
            SizeToContent = SizeToContent.Height,
            Content = new StackPanel
            {
                Margin = new Avalonia.Thickness(24),
                Spacing = 12,
                Children =
                {
                    new TextBlock { Text = $"Hydrogen Radial Solver · {version}", FontSize = 21 },
                    new TextBlock
                    {
                        TextWrapping = Avalonia.Media.TextWrapping.Wrap,
                        Text = "Программа решает радиальное уравнение Шрёдингера для шести состояний атома водорода. " +
                               "Метод Рунге — Кутты четвёртого порядка и встречная пристрелка с дихотомией " +
                               "дают численные энергии и плотности для сравнения с точным решением."
                    }
                }
            }
        };
        await dialog.ShowDialog(this);
    }

    private void OnDataContextChanged(object? sender, EventArgs args)
    {
        DetachViewModel();
        viewModel = DataContext as MainViewModel;
        if (viewModel is null)
        {
            return;
        }
        viewModel.PropertyChanged += OnResultChanged;
        DrawStatePlots(viewModel);
        DrawConvergence(viewModel);
    }

    private void DetachViewModel()
    {
        if (viewModel is not null)
        {
            viewModel.PropertyChanged -= OnResultChanged;
        }
    }

    private void OnResultChanged(object? sender, PropertyChangedEventArgs args)
    {
        if (sender is not MainViewModel model)
        {
            return;
        }
        if (args.PropertyName == nameof(MainViewModel.Runs))
        {
            DrawStatePlots(model);
        }
        else if (args.PropertyName == nameof(MainViewModel.SelectedState))
        {
            DrawDensity(model);
        }
        else if (args.PropertyName == nameof(MainViewModel.Convergence))
        {
            DrawConvergence(model);
        }
    }

    private void DrawStatePlots(MainViewModel model)
    {
        HydrogenPlots.Potentials(PotentialPlot.Plot, model.Runs);
        PotentialPlot.Refresh();
        DrawDensity(model);
    }

    private void DrawDensity(MainViewModel model)
    {
        if (model.SelectedState is not { } state)
        {
            return;
        }
        var comparison = model.Runs.FirstOrDefault(run => run.State == state)?.Comparison;
        HydrogenPlots.Density(DensityPlot.Plot, state, comparison);
        DensityPlot.Refresh();
    }

    private void DrawConvergence(MainViewModel model)
    {
        HydrogenPlots.Convergence(StepPlot.Plot, model.Convergence?.ByStep ?? [], byStep: true);
        HydrogenPlots.Convergence(BoundaryPlot.Plot, model.Convergence?.ByBoundary ?? [], byStep: false);
        StepPlot.Refresh();
        BoundaryPlot.Refresh();
    }

    private void OnShowExportClicked(object? sender, RoutedEventArgs args)
    {
        ExportPanel.IsVisible = !ExportPanel.IsVisible;
    }

    private async void OnBrowseExportFolderClicked(object? sender, RoutedEventArgs args)
    {
        if (viewModel is not { } model || sender is not Button button)
        {
            return;
        }
        button.IsEnabled = false;
        try
        {
            var folders = await StorageProvider.OpenFolderPickerAsync(new FolderPickerOpenOptions
            {
                Title = "Папка для экспорта графиков",
                AllowMultiple = false,
            });
            if (folders.Count == 0)
            {
                return;
            }
            string? parent = folders[0].TryGetLocalPath();
            if (parent is null)
            {
                model.ExportStatus = "Выберите локальную папку для PNG.";
                return;
            }
            ExportFolderInput.Text = parent;
            model.ExportStatus = "";
        }
        catch (Exception exception) when (exception is IOException or UnauthorizedAccessException or COMException)
        {
            model.ExportStatus = $"Не удалось открыть папку. {exception.Message}";
        }
        finally
        {
            button.IsEnabled = true;
        }
    }

    private async void OnExportClicked(object? sender, RoutedEventArgs args)
    {
        if (viewModel is not { } model || sender is not Button button)
        {
            return;
        }
        if (string.IsNullOrWhiteSpace(ExportFolderInput.Text))
        {
            model.ExportStatus = "Укажите папку для PNG.";
            return;
        }

        button.IsEnabled = false;
        model.ExportStatus = "Сохраняются PNG…";
        try
        {
            string parent = Path.GetFullPath(ExportFolderInput.Text.Trim());
            string folder = Path.Combine(parent, $"hydrogen-{DateTime.Now:yyyyMMdd-HHmmss-fffffff}");
            var runs = model.Runs;
            var convergence = model.Convergence;
            int count = await Task.Run(() => HydrogenPlots.Export(folder, runs, convergence));
            model.ExportStatus = $"Сохранено {count} PNG · {folder}";
        }
        catch (Exception exception) when (exception is IOException or UnauthorizedAccessException or ArgumentException or NotSupportedException)
        {
            model.ExportStatus = $"Ошибка экспорта. {exception.Message}";
        }
        finally
        {
            button.IsEnabled = true;
        }
    }

    private static string DefaultExportFolder()
    {
        for (var directory = new DirectoryInfo(AppContext.BaseDirectory);
            directory is not null; directory = directory.Parent)
        {
            if (File.Exists(Path.Combine(directory.FullName, "HydrogenRadialSolver.slnx")))
            {
                return Path.Combine(directory.FullName, "docs");
            }
        }

        return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments), "HydrogenRadialSolver");
    }
}
