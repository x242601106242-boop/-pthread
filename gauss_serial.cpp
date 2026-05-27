#include "gauss_common.h"
#include "simd_utils.h"

#include <algorithm>

static void gaussian_elimination_serial(Matrix &mat, int n, bool use_simd)
{
    for (int pivot = 0; pivot < n; ++pivot)
    {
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
        if (argc < 3 || argc > 5)
        {
            print_usage_common(argv[0], false);
            return 1;
        }

        const int n = std::stoi(argv[1]);
        const std::string input_path = argv[2];
        const int repeat = (argc >= 4) ? std::max(1, std::stoi(argv[3])) : 1;
        const bool use_simd = (argc >= 5) ? parse_simd_flag(argv[4]) : false;

        Matrix source = load_matrix(input_path, n);
        Matrix result;
        double total_ms = 0.0;

        for (int iter = 0; iter < repeat; ++iter)
        {
            result = source;
            total_ms += run_and_measure(
                [&](Matrix &mat, int size)
                {
                    gaussian_elimination_serial(mat, size, use_simd);
                },
                result,
                n);
        }

        const double checksum = matrix_checksum(result, n);
        print_result_csv("serial", n, 1, use_simd, total_ms / repeat, checksum);
        return 0;
    }
    catch (const std::exception &ex)
    {
        std::cerr << ex.what() << '\n';
        return 1;
    }
}
