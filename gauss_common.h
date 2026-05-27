#ifndef GAUSS_COMMON_H
#define GAUSS_COMMON_H

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

using Matrix = std::vector<float>;

inline float &mat_at(Matrix &mat, int n, int row, int col)
{
    return mat[static_cast<std::size_t>(row) * static_cast<std::size_t>(n) + static_cast<std::size_t>(col)];
}

inline float mat_at(const Matrix &mat, int n, int row, int col)
{
    return mat[static_cast<std::size_t>(row) * static_cast<std::size_t>(n) + static_cast<std::size_t>(col)];
}

inline Matrix load_matrix(const std::string &path, int n)
{
    std::ifstream input(path, std::ios::binary);
    if (!input)
    {
        throw std::runtime_error("failed to open input file: " + path);
    }

    Matrix mat(static_cast<std::size_t>(n) * static_cast<std::size_t>(n));
    input.read(reinterpret_cast<char *>(mat.data()),
               static_cast<std::streamsize>(mat.size() * sizeof(float)));
    if (!input)
    {
        throw std::runtime_error("failed to read matrix data from: " + path);
    }

    return mat;
}

inline void save_matrix(const std::string &path, const Matrix &mat)
{
    std::ofstream output(path, std::ios::binary);
    if (!output)
    {
        throw std::runtime_error("failed to open output file: " + path);
    }

    output.write(reinterpret_cast<const char *>(mat.data()),
                 static_cast<std::streamsize>(mat.size() * sizeof(float)));
    if (!output)
    {
        throw std::runtime_error("failed to write matrix data to: " + path);
    }
}

inline Matrix generate_matrix(int n, std::uint32_t seed)
{
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    Matrix mat(static_cast<std::size_t>(n) * static_cast<std::size_t>(n));

    for (int i = 0; i < n; ++i)
    {
        float row_sum = 0.0f;
        for (int j = 0; j < n; ++j)
        {
            float value = dist(rng);
            mat_at(mat, n, i, j) = value;
            if (i != j)
            {
                row_sum += std::fabs(value);
            }
        }
        mat_at(mat, n, i, i) += row_sum + 1.0f;
    }

    return mat;
}

inline double matrix_checksum(const Matrix &mat, int n)
{
    double checksum = 0.0;
    for (int i = 0; i < n; ++i)
    {
        checksum += static_cast<double>(mat_at(mat, n, i, i));
    }
    return checksum;
}

template <typename Func>
inline double run_and_measure(Func &&func, Matrix &mat, int n)
{
    const auto begin = std::chrono::steady_clock::now();
    func(mat, n);
    const auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(end - begin).count();
}

inline void print_usage_common(const char *program_name, bool need_threads)
{
    std::cerr << "Usage: " << program_name;
    if (need_threads)
    {
        std::cerr << " <n> <threads> <input.dat> [repeat] [simd]";
    }
    else
    {
        std::cerr << " <n> <input.dat> [repeat] [simd]";
    }
    std::cerr << '\n';
}

inline bool parse_simd_flag(const std::string &flag)
{
    if (flag == "simd" || flag == "SIMD" || flag == "on" || flag == "1")
    {
        return true;
    }
    if (flag == "nosimd" || flag == "off" || flag == "0")
    {
        return false;
    }
    throw std::runtime_error("invalid simd flag: " + flag);
}

inline void print_result_csv(const std::string &algo,
                             int n,
                             int threads,
                             bool simd_enabled,
                             double avg_time_ms,
                             double checksum)
{
    std::cout << algo << ','
              << n << ','
              << threads << ','
              << (simd_enabled ? 1 : 0) << ','
              << std::fixed << std::setprecision(3) << avg_time_ms << ','
              << std::setprecision(6) << checksum << '\n';
}

#endif
