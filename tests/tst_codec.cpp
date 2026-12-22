// Example and edge-case tests for HuffmanEncoding and HuffmanDecoding.
// Covers requirements 6.3-6.7, 6.9 and 7.1-7.4, 7.7.

#include "huffmandecoding.h"
#include "huffmanencoding.h"
#include "support/generators.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <functional>
#include <queue>

class TstCodec : public QObject {
  Q_OBJECT

private:
  QTemporaryDir tmp;

  QString path(const QString &name) const { return tmp.filePath(name); }

  QString writeFile(const QString &name, const QByteArray &data) {
    QFile f(path(name));
    if (!f.open(QIODevice::WriteOnly)) {
      QTest::qFail("cannot create fixture", __FILE__, __LINE__);
      return QString();
    }
    f.write(data);
    f.close();
    return path(name);
  }

  QByteArray readFile(const QString &p) {
    QFile f(p);
    if (!f.open(QIODevice::ReadOnly)) {
      return QByteArray("<unreadable>");
    }
    return f.readAll();
  }

  // Compress `data` as "in.bin", extract it, and return the extracted bytes.
  // Also verifies completion signals for both classes.
  void roundTrip(const QByteArray &data, QByteArray &result,
                 qint64 *archiveSize = nullptr) {
    QDir(path("out")).removeRecursively();
    QDir().mkpath(path("out"));
    const QString in = writeFile("in.bin", data);
    const QString arc = path("a.frog");

    HuffmanEncoding enc;
    enc.setInputFile(QStringList{in});
    enc.setOutputFile(arc);
    enc.setTotalSize(data.size());
    QSignalSpy encProgress(&enc, &HuffmanEncoding::progressCounted);
    QSignalSpy encEnabled(&enc, &HuffmanEncoding::setEnabled);
    QSignalSpy encError(&enc, &HuffmanEncoding::errorOccurred);
    enc.encoder();
    checkCompletion(encProgress, encEnabled);
    QCOMPARE(encError.count(), 0);
    if (archiveSize) {
      *archiveSize = QFileInfo(arc).size();
    }

    HuffmanDecoding dec;
    dec.setInputFile(arc);
    dec.setOutputFile(path("out"));
    QSignalSpy decProgress(&dec, &HuffmanDecoding::progressCounted);
    QSignalSpy decEnabled(&dec, &HuffmanDecoding::setEnabled);
    QSignalSpy decError(&dec, &HuffmanDecoding::errorOccurred);
    dec.decoder();
    checkCompletion(decProgress, decEnabled);
    QCOMPARE(decError.count(), 0);

    result = readFile(path("out/in.bin"));
  }

  static void checkCompletion(QSignalSpy &progress, QSignalSpy &enabled) {
    QVERIFY(progress.count() > 0);
    QCOMPARE(progress.last().at(0).toInt(), 100);
    QVERIFY(enabled.count() > 0);
    QCOMPARE(enabled.last().at(0).toBool(), true);
  }

private slots:
  void initTestCase() { QVERIFY(tmp.isValid()); }

  void repetitiveTextShrinks() {
    QByteArray data;
    for (int i = 0; i < 500; ++i) {
      data += "the quick brown fox jumps over the lazy dog. ";
    }
    qint64 size = 0;
    QByteArray got;
    roundTrip(data, got, &size);
    QCOMPARE(got, data);
    QVERIFY2(size < data.size(), "archive is not smaller than input");
  }

  void allByteValues() {
    QByteArray data;
    for (int i = 0; i < 256; ++i) {
      data.append(static_cast<char>(i));
    }
    QByteArray got;
    roundTrip(data, got);
    QCOMPARE(got, data);
  }

  void oneRepeatedByte() {
    const QByteArray data(5000, 'a');
    QByteArray got;
    roundTrip(data, got);
    QCOMPARE(got, data);
  }

  void oneByteFile() {
    const QByteArray data("x");
    QByteArray got;
    roundTrip(data, got);
    QCOMPARE(got, data);
  }

  void emptyFile() {
    const QByteArray data;
    QByteArray got;
    roundTrip(data, got);
    QCOMPARE(got, data);
    QVERIFY(QFileInfo::exists(path("out/in.bin")));
    QCOMPARE(QFileInfo(path("out/in.bin")).size(), qint64(0));
  }

  // Feature: version-info-and-unit-tests, Property 8: Compression round trip
  // **Validates: Requirements 6.1, 6.2, 6.3, 6.4, 6.5**
  void propertyCompressionRoundTrip() {
    QVERIFY(rc::check("compress then extract restores names and bytes",
                      [] {
      const auto files = *frogtest::genFileSet();
      frogtest::TestDir dir;
      RC_ASSERT(dir.isValid());
      QDir().mkpath(dir.filePath("out"));

      QStringList inputs;
      qint64 total = 0;
      for (const auto &f : files) {
        const QByteArray data = frogtest::toByteArray(f.data);
        // Names are stored in the archive, so use a dedicated source directory.
        QDir().mkpath(dir.filePath("src"));
        const QString real = dir.write("src/" + QString::fromStdString(f.name), data);
        RC_ASSERT(!real.isEmpty());
        inputs << real;
        total += data.size();
      }

      const QString arc = dir.filePath("a.frog");
      HuffmanEncoding enc;
      enc.setInputFile(inputs);
      enc.setOutputFile(arc);
      enc.setTotalSize(total);
      QSignalSpy encError(&enc, &HuffmanEncoding::errorOccurred);
      enc.encoder();
      RC_ASSERT(encError.count() == 0);

      HuffmanDecoding dec;
      dec.setInputFile(arc);
      dec.setOutputFile(dir.filePath("out"));
      QSignalSpy decError(&dec, &HuffmanDecoding::errorOccurred);
      dec.decoder();
      RC_ASSERT(decError.count() == 0);

      const QStringList extracted =
          QDir(dir.filePath("out")).entryList(QDir::Files, QDir::Name);
      RC_ASSERT(extracted.size() == static_cast<int>(files.size()));
      for (const auto &f : files) {
        const QString name = QString::fromStdString(f.name);
        RC_ASSERT(QFileInfo::exists(dir.filePath("out/" + name)));
        RC_ASSERT(dir.read("out/" + name) == frogtest::toByteArray(f.data));
      }
    }));
  }

  // Feature: version-info-and-unit-tests, Property 9: Archive header structure
  // **Validates: Requirements 6.10, 6.11**
  void propertyArchiveHeaderStructure() {
    QVERIFY(rc::check("archive starts with file count and per-file headers",
                      [] {
      const auto files = *frogtest::genFileSet();
      frogtest::TestDir dir;
      RC_ASSERT(dir.isValid());
      QDir().mkpath(dir.filePath("src"));
      QStringList inputs;
      qint64 total = 0;
      for (const auto &f : files) {
        const QByteArray data = frogtest::toByteArray(f.data);
        const QString real =
            dir.write("src/" + QString::fromStdString(f.name), data);
        RC_ASSERT(!real.isEmpty());
        inputs << real;
        total += data.size();
      }
      const QString arc = dir.filePath("a.frog");
      HuffmanEncoding enc;
      enc.setInputFile(inputs);
      enc.setOutputFile(arc);
      enc.setTotalSize(total);
      enc.encoder();

      const QByteArray a = dir.read("a.frog");
      RC_ASSERT(a.size() > 0);
      RC_ASSERT(static_cast<int>(static_cast<unsigned char>(a[0])) ==
                static_cast<int>(files.size()));
      int pos = 1;
      for (const auto &f : files) {
        const QByteArray name = QByteArray::fromStdString(f.name);
        const QByteArray expectName = "\\" + name + "\\";
        RC_ASSERT(a.mid(pos, expectName.size()) == expectName);
        pos += expectName.size();
        RC_ASSERT(pos + 1024 <= a.size());
        quint32 freq[256] = {0};
        for (std::uint8_t b : f.data) {
          ++freq[b];
        }
        int distinct = 0;
        for (int i = 0; i < 256; ++i) {
          const auto *p =
              reinterpret_cast<const unsigned char *>(a.constData()) + pos +
              4 * i;
          const quint32 got = (quint32(p[0]) << 24) | (quint32(p[1]) << 16) |
                              (quint32(p[2]) << 8) | quint32(p[3]);
          RC_ASSERT(got == freq[i]);
          if (freq[i] > 0) {
            ++distinct;
          }
        }
        pos += 1024;
        // Skip the bit-packed data: total bits of an optimal Huffman code is
        // the sum of all internal node weights, padded to whole bytes.
        // A single distinct byte writes no data.
        if (distinct > 1) {
          std::priority_queue<quint64, std::vector<quint64>,
                              std::greater<quint64>>
              pq;
          for (int i = 0; i < 256; ++i) {
            if (freq[i] > 0) {
              pq.push(freq[i]);
            }
          }
          quint64 bits = 0;
          while (pq.size() > 1) {
            const quint64 x = pq.top();
            pq.pop();
            const quint64 y = pq.top();
            pq.pop();
            bits += x + y;
            pq.push(x + y);
          }
          pos += static_cast<int>((bits + 7) / 8);
        }
      }
      RC_ASSERT(pos == a.size());
    }));
  }

  // Feature: version-info-and-unit-tests, Property 10: Progress is monotonic
  // **Validates: Requirements 6.7, 6.8**
  void propertyProgressMonotonic() {
    QVERIFY(rc::check("compression progress is non-decreasing and ends at 100",
                      [] {
      const auto files = *frogtest::genFileSet();
      frogtest::TestDir dir;
      RC_ASSERT(dir.isValid());
      QDir().mkpath(dir.filePath("src"));
      QStringList inputs;
      qint64 total = 0;
      for (const auto &f : files) {
        const QByteArray data = frogtest::toByteArray(f.data);
        const QString real =
            dir.write("src/" + QString::fromStdString(f.name), data);
        RC_ASSERT(!real.isEmpty());
        inputs << real;
        total += data.size();
      }

      HuffmanEncoding enc;
      enc.setInputFile(inputs);
      enc.setOutputFile(dir.filePath("a.frog"));
      enc.setTotalSize(total);
      QSignalSpy progress(&enc, &HuffmanEncoding::progressCounted);
      enc.encoder();

      RC_ASSERT(progress.count() > 0);
      int prev = 0;
      for (const auto &args : progress) {
        const int v = args.at(0).toInt();
        RC_ASSERT(v >= prev);
        prev = v;
      }
      RC_ASSERT(prev == 100);
    }));
  }

  // Feature: version-info-and-unit-tests, Property 11: Malformed archives never terminate the process
  // **Validates: Requirements 7.4, 7.5, 7.7**
  void propertyMalformedArchives() {
    QVERIFY(rc::check("Feature: version-info-and-unit-tests, Property 11: "
                      "Malformed archives never terminate the process",
                      [] {
      const auto files = *frogtest::genFileSet(200);
      frogtest::TestDir dir;
      RC_ASSERT(dir.isValid());
      QDir().mkpath(dir.filePath("src"));
      QDir().mkpath(dir.filePath("work/dest"));
      QStringList inputs;
      qint64 total = 0;
      for (const auto &f : files) {
        const QByteArray data = frogtest::toByteArray(f.data);
        const QString real =
            dir.write("src/" + QString::fromStdString(f.name), data);
        RC_ASSERT(!real.isEmpty());
        inputs << real;
        total += data.size();
      }
      HuffmanEncoding enc;
      enc.setInputFile(inputs);
      enc.setOutputFile(dir.filePath("a.frog"));
      enc.setTotalSize(total);
      enc.encoder();
      const QByteArray valid = dir.read("a.frog");
      RC_ASSERT(valid.size() > 0);

      QByteArray bad = valid;
      if (*rc::gen::arbitrary<bool>()) {
        // truncated at any offset short of the full archive
        bad.truncate(*rc::gen::inRange<int>(0, valid.size()));
      } else {
        // one byte replaced by a different value
        const int at = *rc::gen::inRange<int>(0, valid.size());
        const int delta = *rc::gen::inRange<int>(1, 256);
        bad[at] = static_cast<char>(
            (static_cast<unsigned char>(valid[at]) + delta) & 0xFF);
      }
      RC_ASSERT(!dir.write("bad.frog", bad).isEmpty());

      // Everything outside work/dest must stay exactly as it is.
      const auto snapshot = [&dir] {
        QMap<QString, QByteArray> m;
        const QString root = dir.path();
        QDirIterator it(root, QDir::AllEntries | QDir::NoDotAndDotDot |
                                  QDir::Hidden,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
          const QString p = it.next();
          const QString rel = QDir(root).relativeFilePath(p);
          if (rel == "work/dest" || rel.startsWith("work/dest/")) {
            continue;
          }
          QFileInfo info(p);
          if (info.isFile()) {
            QFile f(p);
            m.insert(rel, f.open(QIODevice::ReadOnly) ? f.readAll()
                                                      : QByteArray("?"));
          } else {
            m.insert(rel, QByteArray("<dir>"));
          }
        }
        return m;
      };
      const auto before = snapshot();

      HuffmanDecoding dec;
      dec.setInputFile(dir.filePath("bad.frog"));
      dec.setOutputFile(dir.filePath("work/dest"));
      // 'e' = errorOccurred, 'T'/'F' = setEnabled(true/false)
      QByteArray events;
      QObject::connect(&dec, &HuffmanDecoding::errorOccurred, &dec,
                       [&events](const QString &) { events.append('e'); });
      QObject::connect(&dec, &HuffmanDecoding::setEnabled, &dec,
                       [&events](bool on) { events.append(on ? 'T' : 'F'); });
      dec.decoder(); // must return normally

      RC_ASSERT(events.endsWith('T'));
      RC_ASSERT(events.count('e') <= 1);
      if (events.count('e') == 1) {
        RC_ASSERT(events.endsWith("eT"));
      }
      RC_ASSERT(snapshot() == before);
    }));
  }

  void encoderUnopenableOutput() {
    const QString in = writeFile("in2.bin", "hello");
    HuffmanEncoding enc;
    enc.setInputFile(QStringList{in});
    enc.setOutputFile(path("no_such_dir/out.frog"));
    enc.setTotalSize(5);
    QSignalSpy err(&enc, &HuffmanEncoding::errorOccurred);
    QSignalSpy enabled(&enc, &HuffmanEncoding::setEnabled);
    enc.encoder();
    QCOMPARE(err.count(), 1);
    QVERIFY(enabled.count() > 0);
    QCOMPARE(enabled.last().at(0).toBool(), true);
  }

  void encoderUnopenableInput() {
    HuffmanEncoding enc;
    enc.setInputFile(QStringList{path("missing.bin")});
    enc.setOutputFile(path("o3.frog"));
    enc.setTotalSize(1);
    QSignalSpy err(&enc, &HuffmanEncoding::errorOccurred);
    QSignalSpy enabled(&enc, &HuffmanEncoding::setEnabled);
    enc.encoder();
    QCOMPARE(err.count(), 1);
    QVERIFY(enabled.count() > 0);
    QCOMPARE(enabled.last().at(0).toBool(), true);
  }

  void decoderUnopenableArchive() {
    HuffmanDecoding dec;
    dec.setInputFile(path("missing.frog"));
    dec.setOutputFile(path("out"));
    QSignalSpy err(&dec, &HuffmanDecoding::errorOccurred);
    QSignalSpy enabled(&dec, &HuffmanDecoding::setEnabled);
    dec.decoder();
    QCOMPARE(err.count(), 1);
    QVERIFY(enabled.count() > 0);
    QCOMPARE(enabled.last().at(0).toBool(), true);
  }
};

QTEST_GUILESS_MAIN(TstCodec)
#include "tst_codec.moc"
