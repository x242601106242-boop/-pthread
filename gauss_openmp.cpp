#include "gauss_common.h"
#include "simd_utils.h"

#include <algorithm>

#ifdef _OPENMP
#include <omp.h>
#endif

static void gaussian_elimination_openmp(Matrix &mat, int n, int thread_count, bool use_simd)
{
    for (int pivot = 0; pivot < n; ++pivot)
    {
#pragma omp parallel for num_threads(thread_count) schedule(static)
        for (int row = pivot + 1; row < n; ++row)
        {
            if (use_simd)
            {
                eliminate_row_simd(mat, n, pivot, row);
            }
            else
            {
                eliminate_row_scalar(mat, n, pivot, row);
            }
        }
    }
}

int main(int argc, char **argv)
{
    try
    {
        if (argc < 4 || argc > 6)
        {
            print_usage_common(argv[0], true);
            return 1;
        }

        const int n = std::stoi(argv[1]);
        const int threads = std::max(1, std::stoi(argv[2]));
        const std::string input_path = argv[3];
        const int repeat = (argc >= 5) ? std::max(1, std::stoi(argv[4])) : 1;
        const bool use_simd = (argc >= 6) ? parse_simd_flag(argv[5]) : false;

        Matrix source = load_matrix(input_path, n);
        Matrix result;
        double total_ms = 0.0;

        for (int iter = 0; iter < repeat; ++iter)
        {
            result = source;
            total_ms += run_and_measure(
                [&](Matrix &mat, int size)
                {
                    gaussian_elimination_openmp(mat, size, threads, use_simd);
                },
                result,
                n);
        }

        const double checksum = matrix_checksum(result, n);
        print_result_csv("openmp", n, threads, use_simd, total_ms / repeat, checksum);
        return 0;
    }
    catch (const std::exception &ex)
    {
        std::cerr << ex.what() << '\n';
        return 1;
    }
}
