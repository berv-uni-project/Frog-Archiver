#include <QtTest>

#include <rapidcheck.h>

#include <algorithm>
#include <stdexcept>
#include <vector>

#include "prioqueue.h"

class TstPrioQueue : public QObject {
  Q_OBJECT

private slots:
  // Requirement 4.2: pushing onto an empty queue makes it non-empty.
  void pushToEmptyQueue() {
    Queue<int> q;
    QVERIFY(q.isEmpty());
    int v = 5;
    q.push(&v);
    QVERIFY(!q.isEmpty());
    QCOMPARE(q.head(), &v);
  }

  // Requirement 4.3: popping the last element leaves the queue empty.
  void emptyAfterLastPop() {
    Queue<int> q;
    int v = 5;
    q.push(&v);
    QCOMPARE(q.pop(), &v);
    QVERIFY(q.isEmpty());
  }

  // Requirement 7.6: pop and head on an empty queue throw std::out_of_range.
  void popOnEmptyThrows() {
    Queue<int> q;
    QVERIFY_EXCEPTION_THROWN(q.pop(), std::out_of_range);
  }

  void headOnEmptyThrows() {
    Queue<int> q;
    QVERIFY_EXCEPTION_THROWN(q.head(), std::out_of_range);
  }

  // Feature: version-info-and-unit-tests, Property 2: Queue drains in sorted order
  // Validates: Requirements 4.1, 4.3, 4.4, 4.5, 4.6
  void queueDrainsInSortedOrder() {
    const bool ok = rc::check(
        "Queue drains in sorted order",
        [](const std::vector<int> &values) {
          // Branching factors below 2 are clamped to 2 by the constructor.
          const int d = *rc::gen::inRange(-3, 12).as("branching factor");

          // Storage is fixed for the whole iteration so the queue holds valid pointers.
          std::vector<int> storage(values);
          Queue<int> q(d);
          RC_ASSERT(q.isEmpty());
          for (std::size_t i = 0; i < storage.size(); ++i) {
            q.push(&storage[i]);
          }

          std::vector<int> popped;
          while (!q.isEmpty()) {
            popped.push_back(*q.pop());
          }

          RC_ASSERT(popped.size() == values.size());
          RC_ASSERT(std::is_sorted(popped.begin(), popped.end()));
          std::vector<int> expected(values);
          std::sort(expected.begin(), expected.end());
          RC_ASSERT(popped == expected);
          RC_ASSERT(q.isEmpty());
        });
    QVERIFY(ok);
  }

  // Feature: version-info-and-unit-tests, Property 3: Head is the minimum and does not remove
  // Validates: Requirements 4.7
  void headIsMinimumAndDoesNotRemove() {
    const bool ok = rc::check(
        "Head is the minimum and does not remove",
        []() {
          const auto values = *rc::gen::nonEmpty<std::vector<int>>().as("values");
          const int d = *rc::gen::inRange(-3, 12).as("branching factor");

          std::vector<int> storage(values);
          Queue<int> q(d);
          for (std::size_t i = 0; i < storage.size(); ++i) {
            q.push(&storage[i]);
          }

          const int minimum = *std::min_element(values.begin(), values.end());
          for (int call = 0; call < 3; ++call) {
            RC_ASSERT(!q.isEmpty());
            RC_ASSERT(*q.head() == minimum);
          }

          // Contents unchanged: draining still yields every pushed value, sorted.
          std::vector<int> popped;
          while (!q.isEmpty()) {
            popped.push_back(*q.pop());
          }
          std::vector<int> expected(values);
          std::sort(expected.begin(), expected.end());
          RC_ASSERT(popped == expected);
        });
    QVERIFY(ok);
  }
};

QTEST_APPLESS_MAIN(TstPrioQueue)
#include "tst_prioqueue.moc"
