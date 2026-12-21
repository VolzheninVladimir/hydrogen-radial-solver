using System.Runtime.InteropServices;

namespace HydrogenApp.Logic;

public static class HydrogenCoreClient
{
    private const string Library = "HydrogenCore.dll";

    public static int Ping() => CorePing();

    public static bool HasSolverExports()
    {
        if (!NativeLibrary.TryLoad(Library, typeof(HydrogenCoreClient).Assembly,
            DllImportSearchPath.AssemblyDirectory, out nint library))
        {
            return false;
        }

        try
        {
            return NativeLibrary.TryGetExport(library, "core_get_grid_size", out _)
                && NativeLibrary.TryGetExport(library, "core_solve_state", out _);
        }
        finally
        {
            NativeLibrary.Free(library);
        }
    }

    public static RadialSolution Solve(HydrogenState state, SolverSettings settings)
    {
        settings.Validate();
        int capacity = CoreGetGridSize(settings.RMin, settings.RMax, settings.Step);
        if (capacity < 0)
        {
            throw new SolverException(capacity);
        }
        if (capacity is < 2 or > SolverSettings.MaximumGridSize)
        {
            throw new SolverException("Ядро вернуло недопустимый размер сетки.");
        }

        var input = new NativeParams
        {
            N = state.N,
            L = state.L,
            Step = settings.Step,
            RMin = settings.RMin,
            RMax = settings.RMax,
            Tolerance = settings.Tolerance,
            Method = 0, // METHOD_BIDIRECTIONAL_BISECTION
        };
        var radius = new double[capacity];
        var chi = new double[capacity];
        int status = CoreSolveState(in input, out NativeResult output, radius, chi, capacity);
        if (status != 0)
        {
            throw new SolverException(status);
        }
        if (output.PointsWritten < 2 || output.PointsWritten > capacity ||
            !double.IsFinite(output.Energy) || output.Energy >= 0)
        {
            throw new SolverException("Ядро вернуло недопустимый результат.");
        }

        Array.Resize(ref radius, output.PointsWritten);
        Array.Resize(ref chi, output.PointsWritten);
        for (int i = 0; i < radius.Length; i++)
        {
            if (!double.IsFinite(radius[i]) || radius[i] <= 0 ||
                !double.IsFinite(chi[i] * chi[i]) || (i > 0 && radius[i] <= radius[i - 1]))
            {
                throw new SolverException("Ядро вернуло некорректную радиальную сетку или χ(r).");
            }
        }

        return new RadialSolution(output.Energy, radius, chi);
    }

    [DllImport(Library, EntryPoint = "core_ping", ExactSpelling = true,
        CallingConvention = CallingConvention.Cdecl)]
    private static extern int CorePing();

    [DllImport(Library, EntryPoint = "core_get_grid_size", ExactSpelling = true,
        CallingConvention = CallingConvention.Cdecl)]
    private static extern int CoreGetGridSize(double rMin, double rMax, double step);

    [DllImport(Library, EntryPoint = "core_solve_state", ExactSpelling = true,
        CallingConvention = CallingConvention.Cdecl)]
    private static extern int CoreSolveState(in NativeParams input, out NativeResult output,
        [Out] double[] radius, [Out] double[] chi, int capacity);

    [StructLayout(LayoutKind.Sequential)]
    private struct NativeParams
    {
        public int N;
        public int L;
        public double Step;
        public double RMin;
        public double RMax;
        public double Tolerance;
        public int Method;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct NativeResult
    {
        public double Energy;
        public double TurningPoint;
        public int NodeCount;
        public int Iterations;
        public int PointsWritten;
    }
}
