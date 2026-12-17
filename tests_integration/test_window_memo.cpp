// Общий расчёт окна по категориям (wallet-report#32, src/window_memo.hpp). Базе не нужен:
// проверяется только логика «посчитать один раз на (ключ, валидатор)», в том числе при
// параллельных запросах — именно так приходят /expense-structure и /expense-biggest-moves.
#include "window_memo.hpp"

#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <vector>

#include "test_framework.hpp"

namespace {

reports_repo::ReportResult result_with_total(const std::string& total) {
    reports_repo::ReportResult r;
    r.total_eq = total;
    return r;
}

} // namespace

TEST(window_memo_computes_once_per_key_and_validator) {
    window_memo::Memo memo(8);
    int calls = 0;
    auto compute = [&] {
        ++calls;
        return result_with_total("42");
    };
    CHECK_EQ(memo.get_or_compute("k", "v1", compute).total_eq, std::string("42"));
    CHECK_EQ(memo.get_or_compute("k", "v1", compute).total_eq, std::string("42"));
    CHECK_EQ(calls, 1);

    // другой ключ — своя запись; другой валидатор (была запись в леджер) — пересчёт
    memo.get_or_compute("other", "v1", compute);
    CHECK_EQ(calls, 2);
    memo.get_or_compute("k", "v2", compute);
    CHECK_EQ(calls, 3);
    memo.get_or_compute("k", "v2", compute);
    CHECK_EQ(calls, 3);
}

TEST(window_memo_parallel_requests_share_one_computation) {
    window_memo::Memo memo(8);
    std::atomic<int> calls{0};
    std::vector<std::thread> threads;
    std::vector<std::string> totals(6);
    for (int i = 0; i < 6; ++i) {
        threads.emplace_back([&, i] {
            totals[i] = memo
                            .get_or_compute("k", "v1",
                                            [&] {
                                                ++calls;
                                                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                                                return result_with_total("7");
                                            })
                            .total_eq;
        });
    }
    for (auto& t : threads) t.join();
    CHECK_EQ(calls.load(), 1);
    for (const auto& t : totals) CHECK_EQ(t, std::string("7"));
}

TEST(window_memo_failed_computation_is_not_remembered) {
    window_memo::Memo memo(8);
    CHECK_THROWS(memo.get_or_compute("k", "v1", []() -> reports_repo::ReportResult {
        throw std::runtime_error("db down");
    }));
    int calls = 0;
    auto r = memo.get_or_compute("k", "v1", [&] {
        ++calls;
        return result_with_total("1");
    });
    CHECK_EQ(calls, 1);
    CHECK_EQ(r.total_eq, std::string("1"));
}

TEST(window_memo_is_bounded_by_entry_count) {
    window_memo::Memo memo(3);
    for (int i = 0; i < 10; ++i) {
        memo.get_or_compute("k" + std::to_string(i), "v", [] { return result_with_total("0"); });
    }
    CHECK(memo.entries() <= 3);
}
