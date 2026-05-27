#include "gauss_common.h"
#include "simd_utils.h"

#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <vector>

#if __has_include(<pthread.h>)
#include <pthread.h>
#define GAUSS_HAS_PTHREAD 1
#elif defined(_WIN32)
#include <windows.h>
#define GAUSS_HAS_PTHREAD 0
#else
#error "No pthread support found on this platform."
#define GAUSS_HAS_PTHREAD 0
#endif

#if GAUSS_HAS_PTHREAD
struct PthreadBarrier
{
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    int count;
    int waiting;
    int generation;
};

static void barrier_init(PthreadBarrier *barrier, int count)
{
    pthread_mutex_init(&barrier->mutex, nullptr);
    pthread_cond_init(&barrier->cond, nullptr);
    barrier->count = count;
    barrier->waiting = 0;
    barrier->generation = 0;
}

static void barrier_destroy(PthreadBarrier *barrier)
{
    pthread_cond_destroy(&barrier->cond);
    pthread_mutex_destroy(&barrier->mutex);
}

static void barrier_wait(PthreadBarrier *barrier)
{
    pthread_mutex_lock(&barrier->mutex);
    const int local_generation = barrier->generation;
    ++barrier->waiting;

    if (barrier->waiting == barrier->count)
    {
        barrier->waiting = 0;
        ++barrier->generation;
        pthread_cond_broadcast(&barrier->cond);
    }
    else
    {
        while (local_generation == barrier->generation)
        {
            pthread_cond_wait(&barrier->cond, &barrier->mutex);
        }
    }

    pthread_mutex_unlock(&barrier->mutex);
}
#else
class PthreadBarrier
{
public:
    explicit PthreadBarrier(int count) : count_(count), waiting_(0), generation_(0) {}

    void wait()
    {
        const LONG local_generation = generation_;
        const LONG arrived = InterlockedIncrement(&waiting_);
        if (arrived == count_)
        {
            waiting_ = 0;
            InterlockedIncrement(&generation_);
            return;
        }

        while (generation_ == local_generation)
        {
            Sleep(0);
        }
    }

private:
    LONG count_;
    volatile LONG waiting_;
    volatile LONG generation_;
};
#endif

struct WorkerContext
{
    Matrix *mat;
    int n;
    int thread_id;
    int thread_count;
    int pivot;
    bool stop;
    bool use_simd;
    PthreadBarrier *start_barrier;
    PthreadBarrier *finish_barrier;
};

static void eliminate_assigned_rows(WorkerContext *ctx)
{
    for (int row = ctx->pivot + 1 + ctx->thread_id; row < ctx->n; row += ctx->thread_count)
    {
        if (ctx->use_simd)
        {
            eliminate_row_simd(*ctx->mat, ctx->n, ctx->pivot, row);
        }
        else
        {
            eliminate_row_scalar(*ctx->mat, ctx->n, ctx->pivot, row);
        }
    }
}

#if GAUSS_HAS_PTHREAD
static void *pthread_worker(void *arg)
{
    auto *ctx = static_cast<WorkerContext *>(arg);
    while (true)
    {
        barrier_wait(ctx->start_barrier);
        if (ctx->stop)
        {
            break;
        }
        eliminate_assigned_rows(ctx);
        barrier_wait(ctx->finish_barrier);
    }
    return nullptr;
}
#else
static DWORD WINAPI pthread_worker(LPVOID arg)
{
    auto *ctx = static_cast<WorkerContext *>(arg);
    while (true)
    {
        ctx->start_barrier->wait();
        if (ctx->stop)
        {
            break;
        }
        eliminate_assigned_rows(ctx);
        ctx->finish_barrier->wait();
    }
    return 0;
}
#endif

static void gaussian_elimination_pthread(Matrix &mat, int n, int thread_count, bool use_simd)
{
    if (thread_count <= 1)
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
        return;
    }

#if GAUSS_HAS_PTHREAD
    PthreadBarrier start_barrier;
    PthreadBarrier finish_barrier;
    barrier_init(&start_barrier, thread_count + 1);
    barrier_init(&finish_barrier, thread_count + 1);

    std::vector<pthread_t> threads(static_cast<std::size_t>(thread_count));
    std::vector<WorkerContext> contexts(static_cast<std::size_t>(thread_count));

    for (int tid = 0; tid < thread_count; ++tid)
    {
        contexts[static_cast<std::size_t>(tid)] = WorkerContext{
            &mat,
            n,
            tid,
            thread_count,
            0,
            false,
            use_simd,
            &start_barrier,
            &finish_barrier};

        const int rc = pthread_create(&threads[static_cast<std::size_t>(tid)],
                                      nullptr,
                                      pthread_worker,
                                      &contexts[static_cast<std::size_t>(tid)]);
        if (rc != 0)
        {
            barrier_destroy(&start_barrier);
            barrier_destroy(&finish_barrier);
            throw std::runtime_error("failed to create pthread worker");
        }
    }

    for (int pivot = 0; pivot < n; ++pivot)
    {
        for (int tid = 0; tid < thread_count; ++tid)
        {
            contexts[static_cast<std::size_t>(tid)].pivot = pivot;
        }
        barrier_wait(&start_barrier);
        barrier_wait(&finish_barrier);
    }

    for (int tid = 0; tid < thread_count; ++tid)
    {
        contexts[static_cast<std::size_t>(tid)].stop = true;
    }
    barrier_wait(&start_barrier);

    for (int tid = 0; tid < thread_count; ++tid)
    {
        pthread_join(threads[static_cast<std::size_t>(tid)], nullptr);
    }

    barrier_destroy(&start_barrier);
    barrier_destroy(&finish_barrier);
#else
    PthreadBarrier start_barrier(thread_count + 1);
    PthreadBarrier finish_barrier(thread_count + 1);

    std::vector<HANDLE> threads(static_cast<std::size_t>(thread_count), nullptr);
    std::vector<WorkerContext> contexts(static_cast<std::size_t>(thread_count));

    for (int tid = 0; tid < thread_count; ++tid)
    {
        contexts[static_cast<std::size_t>(tid)] = WorkerContext{
            &mat,
            n,
            tid,
            thread_count,
            0,
            false,
            use_simd,
            &start_barrier,
            &finish_barrier};
        threads[static_cast<std::size_t>(tid)] =
            CreateThread(nullptr,
                         0,
                         pthread_worker,
                         &contexts[static_cast<std::size_t>(tid)],
                         0,
                         nullptr);
        if (threads[static_cast<std::size_t>(tid)] == nullptr)
        {
            throw std::runtime_error("failed to create Win32 worker thread");
        }
    }

    for (int pivot = 0; pivot < n; ++pivot)
    {
        for (int tid = 0; tid < thread_count; ++tid)
        {
            contexts[static_cast<std::size_t>(tid)].pivot = pivot;
        }
        start_barrier.wait();
        finish_barrier.wait();
    }

    for (int tid = 0; tid < thread_count; ++tid)
    {
        contexts[static_cast<std::size_t>(tid)].stop = true;
    }
    start_barrier.wait();

    for (HANDLE thread : threads)
    {
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }
#endif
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
                    gaussian_elimination_pthread(mat, size, threads, use_simd);
                },
                result,
                n);
        }

        const double checksum = matrix_checksum(result, n);
        print_result_csv("pthread", n, threads, use_simd, total_ms / repeat, checksum);
        return 0;
    }
    catch (const std::exception &ex)
    {
        std::cerr << ex.what() << '\n';
        return 1;
    }
}
