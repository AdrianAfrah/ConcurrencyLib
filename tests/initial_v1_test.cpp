#include "v1.h"
#include <cassert>
#include <iostream>
#include <thread>

static void Initilize() {
  v1::MpscQueue<int, 8> queue(8);
  assert(queue.empty());
  assert(queue.full() == false);
  assert(queue.size() == 8);

  queue.push(1);
  queue.push(2);

  assert(queue.empty() == false);
  assert(queue.full() == false);

  queue.push(3);
  queue.push(4);
  queue.push(5);
  queue.push(6);
  queue.push(7);
  queue.push(8);
  assert(queue.full() == true);
  assert(queue.empty() == false);

  std::cout << "Initilize passed!" << '\n';
}

static void SPSCQueueTest() {
  v1::MpscQueue<int, 8> queue(8);

  std::thread producer([&queue]() {
    for (int i = 0; i < 8; ++i) {
      while (!queue.push(i)) {
        std::this_thread::yield();
      }
    }
  });

  std::thread consumer([&queue]() {
    for (int i = 0; i < 8; ++i) {
      int value{};
      while (queue.pop(value) == false) {
        std::this_thread::yield();
      }
      assert(value == i);
    }
  });

  producer.join();
  consumer.join();

  std::cout << "SPSCQueueTest passed!" << '\n';
}

static void MPSCQueueTest() {
  v1::MpscQueue<int, 8> queue(8);

  std::thread producer1([&queue]() {
    for (int i = 0; i < 4; ++i) {
      while (!queue.push(i)) {
        std::this_thread::yield();
      }
    }
  });

  std::thread producer2([&queue]() {
    for (int i = 4; i < 8; ++i) {
      while (!queue.push(i)) {
        std::this_thread::yield();
      }
    }
  });

  std::thread consumer([&queue]() {
    for (int i = 0; i < 8; ++i) {
      int value{};
      while (queue.pop(value) == false) {
        std::this_thread::yield();
      }
      assert(value >= 0 && value < 8);
      printf("Consumed: %d\n", value);
    }
  });

  producer1.join();
  producer2.join();
  consumer.join();

  std::cout << "MPSCQueueTest passed!" << '\n';
}

int main() {

  std::cout << "Running tests..." << '\n';

  Initilize();
  SPSCQueueTest();
  MPSCQueueTest();

  std::cout << "All tests passed!" << '\n';

  return 0;
}
