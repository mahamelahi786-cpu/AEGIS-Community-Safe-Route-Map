#include "check.h"
#include <atomic>
#include <thread>
#include "server/ds/blocking_queue.h"
#include "server/ds/circular_queue.h"

int main() {
    // Empty and full behaviour.
    CircularQueue<int> q(3);
    int x = 0;
    CHECK(q.empty());
    CHECK(!q.dequeue(x));
    CHECK(q.enqueue(1));
    CHECK(q.enqueue(2));
    CHECK(q.enqueue(3));
    CHECK(q.full());
    CHECK(!q.enqueue(4));

    // FIFO order.
    CHECK(q.dequeue(x)); CHECK(x == 1);
    CHECK(q.dequeue(x)); CHECK(x == 2);

    // Wrap-around many times.
    for (int round = 0; round < 1000; round++) {
        CHECK(q.enqueue(round));
        CHECK(q.dequeue(x));
    }
    CHECK(q.size() == 1);
    CHECK(q.dequeue(x)); CHECK(x == 999);
    CHECK(q.empty());

    // Two producers and one consumer: no job may be lost.
    BlockingQueue<int> bq(256);
    std::atomic<long long> sumPushed(0);
    long long sumPopped = 0;
    int popped = 0;

    auto producer = [&](int base) {
        for (int i = 0; i < 5000; i++) {
            int v = base + i;
            while (!bq.push(v)) std::this_thread::yield();
            sumPushed += v;
        }
    };
    std::thread p1(producer, 0), p2(producer, 100000);
    std::thread c([&] {
        int v;
        while (bq.pop(v)) { sumPopped += v; popped++; }
    });
    p1.join();
    p2.join();
    bq.close();
    c.join();

    CHECK(popped == 10000);
    CHECK(sumPopped == sumPushed.load());
    TEST_DONE();
}
