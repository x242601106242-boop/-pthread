#include "gauss_common.h"

#include <algorithm>

int main(int argc, char **argv)
{
    try
    {
        if (argc < 3 || argc > 4)
        {
            std::cerr << "Usage: " << argv[0] << " <n> <output.dat> [seed]\n";
            return 1;
        }

        const int n = std::stoi(argv[1]);
        const std::string output_path = argv[2];
        const std::uint32_t seed = (argc >= 4) ? static_cast<std::uint32_t>(std::stoul(argv[3])) : 314159265u;

        const Matrix mat = generate_matrix(n, seed);
        save_matrix(output_path, mat);
        std::cout << "generated," << n << ',' << output_path << ',' << seed << '\n';
        return 0;
    }
    catch (const std::exception &ex)
    {
        std::cerr << ex.what() << '\n';
        return 1;
    }
}
