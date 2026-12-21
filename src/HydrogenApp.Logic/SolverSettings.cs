namespace HydrogenApp.Logic;

public sealed record SolverSettings(double Step, double RMin, double RMax, double Tolerance)
{
    internal const int MaximumGridSize = 250_000;

    public static SolverSettings Default { get; } = new(0.005, 0.0001, 60, 1e-10);

    public void Validate()
    {
        if (!double.IsFinite(RMin) || !double.IsFinite(RMax) || RMin <= 0 || RMax <= RMin)
        {
            throw new ArgumentException("Границы должны удовлетворять 0 < rₘᵢₙ < Rₘₐₓ.");
        }
        if (!double.IsFinite(Step) || Step <= 0 || Step > RMax - RMin || RMin + Step <= RMin)
        {
            throw new ArgumentException("Введите положительный шаг h, не превышающий длину интервала.");
        }
        if (!double.IsFinite(Tolerance) || Tolerance <= 0)
        {
            throw new ArgumentException("Точность поиска энергии должна быть положительной.");
        }
        if (Math.Ceiling((RMax - RMin) / Step) + 16 > MaximumGridSize)
        {
            throw new ArgumentException("Сетка слишком велика. Увеличьте шаг h или уменьшите Rₘₐₓ.");
        }
    }
}

public sealed record RadialSolution(double Energy, double[] Radius, double[] Chi);

public sealed class SolverException : Exception
{
    public SolverException(string message) : base(message) { }

    internal SolverException(int status) : this(status switch
    {
        -1 => "Ядро отклонило параметры расчёта.",
        -2 => "Ядру не хватило места в буфере сетки.",
        -3 => "Ядро не нашло уровень энергии при этих параметрах.",
        -4 => "Внутренняя ошибка численного ядра.",
        _ => $"Неизвестный код ошибки ядра ({status}).",
    }) { }
}
