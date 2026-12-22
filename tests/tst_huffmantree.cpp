#include <QtTest>
#include <rapidcheck.h>

#include <map>
#include <memory>
#include <string>
#include <type_traits>

#include "huffmantree.h"
#include "prioqueue.h"

class TstHuffmanTree : public QObject {
  Q_OBJECT

private slots:
  // Requirements 5.1: a new tree has frequency 0 and no children.
  void newTreeHasZeroFreqAndNoChildren() {
    Tree t;
    QCOMPARE(t.get_freq(), 0u);
    QVERIFY(t.get_left() == nullptr);
    QVERIFY(t.get_right() == nullptr);
  }

  // Feature: version-info-and-unit-tests, Property 4: Tree setters and getters round trip
  // **Validates: Requirements 5.2**
  void treeSettersAndGettersRoundTrip() {
    QVERIFY(rc::check("set_freq/set_char are read back by the getters",
                      [](unsigned int freq, unsigned char ch) {
                        Tree t;
                        t.set_freq(freq);
                        t.set_char(ch);
                        RC_ASSERT(t.get_freq() == freq);
                        RC_ASSERT(t.get_char() == ch);
                      }));
  }
  // Feature: version-info-and-unit-tests, Property 5: Tree comparison follows frequency
  // **Validates: Requirements 5.3**
  void treeComparisonFollowsFrequency() {
    QVERIFY(rc::check("comparison operators match comparisons of root frequencies",
                      [](unsigned int a, unsigned int b) {
                        Tree ta, tb;
                        ta.set_freq(a);
                        tb.set_freq(b);
                        RC_ASSERT((ta == tb) == (a == b));
                        RC_ASSERT((ta != tb) == (a != b));
                        RC_ASSERT((ta < tb) == (a < b));
                        RC_ASSERT((ta <= tb) == (a <= b));
                        RC_ASSERT((ta > tb) == (a > b));
                        RC_ASSERT((ta >= tb) == (a >= b));
                      }));
  }

  // Feature: version-info-and-unit-tests, Property 6: Code lookup round trip
  // **Validates: Requirements 5.4, 5.5**
  void codeLookupRoundTrip() {
    QVERIFY(rc::check(
        "get_huf_char(huffman code of b) returns b for every present byte",
        []() {
          const auto freqs = *rc::gen::suchThat(
              rc::gen::container<std::map<unsigned char, unsigned int>>(
                  rc::gen::arbitrary<unsigned char>(),
                  rc::gen::inRange<unsigned int>(1, 1000)),
              [](const std::map<unsigned char, unsigned int> &m) {
                return m.size() >= 2;
              });

          // Build the tree the same way the encoder does. The wrapper Tree
          // objects are not deleted, because ~Tree frees the whole subtree.
          Queue<Tree> q(3);
          for (const auto &kv : freqs) {
            Tree *leaf = new Tree;
            leaf->set_freq(kv.second);
            leaf->set_char(kv.first);
            q.push(leaf);
          }
          Tree *t1 = nullptr;
          do {
            t1 = q.pop();
            if (!q.isEmpty()) {
              Tree *t2 = q.pop();
              Tree *merged = new Tree;
              merged->set_freq(t1->get_freq() + t2->get_freq());
              merged->set_left(t1->get_root());
              merged->set_right(t2->get_root());
              q.push(merged);
            }
          } while (!q.isEmpty());
          std::unique_ptr<Tree> tree(t1);

          for (const auto &kv : freqs) {
            std::string code;
            tree->huffman(tree->get_root(), kv.first, "", code);
            RC_ASSERT(!code.empty());
            unsigned char out = 0;
            RC_ASSERT(tree->get_huf_char(code, out));
            RC_ASSERT(out == kv.first);
          }
        }));
  }

  // Feature: version-info-and-unit-tests, Property 7: Character formatting
  // **Validates: Requirements 5.7, 5.8**
  void characterFormatting() {
    QVERIFY(rc::check("print_char formats control/space as /ooo, else the char", [](unsigned char c) {
      Tree t;
      t.set_char(c);
      const std::string out = t.print_char(t.get_root());

      // Control characters in the C locale: 0-31 and 127. Bytes >= 128 are not
      // control characters there and are returned as-is.
      const bool escaped = c < 32 || c == 127 || c == ' ';
      if (escaped) {
        RC_ASSERT(out.size() == 4u);
        RC_ASSERT(out[0] == '/');
        int value = 0;
        for (int i = 1; i < 4; ++i) {
          RC_ASSERT(out[i] >= '0' && out[i] <= '7');
          value = value * 8 + (out[i] - '0');
        }
        RC_ASSERT(value == static_cast<int>(c));
      } else {
        RC_ASSERT(out == std::string(1, static_cast<char>(c)));
      }
    }));
  }

  // Requirements 5.4: known codes for a small tree.
  //        root
  //       /    \
  //     'a'    (*)
  //           /   \
  //         'b'   'c'
  void knownCodesForSmallTree() {
    Tree t;
    using Node = std::remove_pointer_t<decltype(t.get_root())>;

    Node *a = new Node;
    a->ch = 'a';
    Node *b = new Node;
    b->ch = 'b';
    Node *c = new Node;
    c->ch = 'c';
    Node *inner = new Node;
    inner->left = b;
    inner->right = c;

    t.set_left(a);
    t.set_right(inner);

    std::string code;
    t.huffman(t.get_root(), 'a', "", code);
    QCOMPARE(code, std::string("0"));
    t.huffman(t.get_root(), 'b', "", code);
    QCOMPARE(code, std::string("10"));
    t.huffman(t.get_root(), 'c', "", code);
    QCOMPARE(code, std::string("11"));
  }

  // Requirements 5.6: get_huf_char is false for an internal node.
  void getHufCharFalseForInternalNode() {
    Tree t;
    using Node = std::remove_pointer_t<decltype(t.get_root())>;

    Node *a = new Node;
    a->ch = 'a';
    Node *b = new Node;
    b->ch = 'b';
    Node *c = new Node;
    c->ch = 'c';
    Node *inner = new Node;
    inner->left = b;
    inner->right = c;
    t.set_left(a);
    t.set_right(inner);

    unsigned char out = 'x';
    QVERIFY(!t.get_huf_char("1", out));
    QCOMPARE(out, static_cast<unsigned char>('x'));
    QVERIFY(!t.get_huf_char("", out)); // root is internal too

    QVERIFY(t.get_huf_char("0", out));
    QCOMPARE(out, static_cast<unsigned char>('a'));
  }
};

QTEST_APPLESS_MAIN(TstHuffmanTree)
#include "tst_huffmantree.moc"
