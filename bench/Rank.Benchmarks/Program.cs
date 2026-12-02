using BenchmarkDotNet.Running;

// BenchmarkSwitcher discovers every [Benchmark] class in this assembly, so
// `--filter '*MatMul*'` selects classes by name without editing this file.
// Always run in Release: dotnet run -c Release --project bench/Rank.Benchmarks -- --filter '*'
BenchmarkSwitcher.FromAssembly(typeof(Program).Assembly).Run(args);
