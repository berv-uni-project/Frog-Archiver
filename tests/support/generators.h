// Shared RapidCheck generators and temp-directory helper for the Frog Archiver tests.
// Include as: #include "support/generators.h"
#ifndef FROG_TESTS_SUPPORT_GENERATORS_H
#define FROG_TESTS_SUPPORT_GENERATORS_H

#include <rapidcheck.h>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QString>
#include <QTemporaryDir>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace frogtest {

using Bytes = std::vector<std::uint8_t>;

// One generated input file: a plain file name and its content.
struct GenFile {
    std::string name;
    Bytes data;
};

// A parsed `git describe --long` string, `v<M>.<m>.<p>-<N>-g<hex>`.
struct GenDescribe {
    int major;
    int minor;
    int patch;
    int count;
    std::string text;
};

inline QByteArray toByteArray(const Bytes &b)
{
    return QByteArray(reinterpret_cast<const char *>(b.data()), static_cast<int>(b.size()));
}

// Random byte vectors with length in [minLen, maxLen]. Biased toward inputs that
// exercise Huffman edge cases: small alphabets, one byte total, one repeated
// byte, and (when maxLen >= 256) every byte value present.
inline rc::Gen<Bytes> genBytes(std::size_t maxLen = 512, std::size_t minLen = 0)
{
    if (maxLen < minLen) {
        maxLen = minLen;
    }
    const std::size_t lo = minLen;
    const std::size_t hi = maxLen;
    const std::size_t lenLo = std::max<std::size_t>(lo, 1);
    const std::size_t lenHi = std::max<std::size_t>(hi, lenLo);

    auto anyBytes = rc::gen::mapcat(rc::gen::inRange<std::size_t>(lo, hi + 1), [](std::size_t n) {
        return rc::gen::container<Bytes>(n, rc::gen::arbitrary<std::uint8_t>());
    });

    auto smallAlphabet = rc::gen::mapcat(
        rc::gen::pair(rc::gen::inRange<std::size_t>(2, 5), rc::gen::inRange<std::size_t>(lo, hi + 1)),
        [](std::pair<std::size_t, std::size_t> p) {
            return rc::gen::mapcat(
                rc::gen::container<Bytes>(p.first, rc::gen::arbitrary<std::uint8_t>()),
                [p](Bytes alphabet) {
                    return rc::gen::container<Bytes>(p.second, rc::gen::elementOf(alphabet));
                });
        });

    auto repeated = rc::gen::apply(
        [](std::uint8_t b, std::size_t n) { return Bytes(n, b); },
        rc::gen::arbitrary<std::uint8_t>(),
        rc::gen::inRange<std::size_t>(lenLo, lenHi + 1));

    auto oneByte = rc::gen::map(rc::gen::arbitrary<std::uint8_t>(),
                                [](std::uint8_t b) { return Bytes(1, b); });

    if (lo > 1) {
        // A single byte would violate the minimum length.
        oneByte = repeated;
    }

    if (hi >= 256) {
        auto allValues = rc::gen::map(rc::gen::arbitrary<std::uint8_t>(), [lo](std::uint8_t pad) {
            Bytes v;
            for (int i = 0; i < 256; ++i) {
                v.push_back(static_cast<std::uint8_t>(i));
            }
            while (v.size() < lo) {
                v.push_back(pad);
            }
            return v;
        });
        return rc::gen::oneOf(anyBytes, smallAlphabet, repeated, oneByte, allValues);
    }
    return rc::gen::oneOf(anyBytes, smallAlphabet, repeated, oneByte);
}

// One to five files, distinct names (letters and digits, 1 to 12 characters),
// each with non-empty content.
inline rc::Gen<std::vector<GenFile>> genFileSet(std::size_t maxFileLen = 600)
{
    auto nameChar = rc::gen::element<char>(
        'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o', 'p', 'q', 'r',
        's', 't', 'u', 'v', 'w', 'x', 'y', 'z', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J',
        'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', '0', '1',
        '2', '3', '4', '5', '6', '7', '8', '9');
    auto name = rc::gen::mapcat(rc::gen::inRange<std::size_t>(1, 13), [nameChar](std::size_t n) {
        return rc::gen::container<std::string>(n, nameChar);
    });
    auto file = rc::gen::apply(
        [](std::string n, Bytes d) { return GenFile{std::move(n), std::move(d)}; },
        name,
        genBytes(maxFileLen, 1));

    return rc::gen::mapcat(rc::gen::inRange<std::size_t>(1, 6), [file](std::size_t count) {
        // Names are compared case-insensitively so the set is safe on Windows and macOS.
        return rc::gen::uniqueBy<std::vector<GenFile>>(count, file, [](const GenFile &f) {
            return QString::fromStdString(f.name).toLower().toStdString();
        });
    });
}

// Parsed describe values plus the string `v<M>.<m>.<p>-<N>-g<hex>`; numbers 0..999.
inline rc::Gen<GenDescribe> genDescribeParts()
{
    auto num = rc::gen::inRange<int>(0, 1000);
    auto hexChar = rc::gen::map(rc::gen::inRange<int>(0, 16),
                                [](int i) { return "0123456789abcdef"[i]; });
    auto hex = rc::gen::mapcat(rc::gen::inRange<std::size_t>(7, 13), [hexChar](std::size_t n) {
        return rc::gen::container<std::string>(n, hexChar);
    });
    return rc::gen::apply(
        [](int M, int m, int p, int N, std::string h) {
            GenDescribe d;
            d.major = M;
            d.minor = m;
            d.patch = p;
            d.count = N;
            d.text = "v" + std::to_string(M) + "." + std::to_string(m) + "." + std::to_string(p)
                     + "-" + std::to_string(N) + "-g" + h;
            return d;
        },
        num, num, num, num, hex);
}

// Just the describe string.
inline rc::Gen<std::string> genDescribe()
{
    return rc::gen::map(genDescribeParts(), [](const GenDescribe &d) { return d.text; });
}

// Owns a temporary directory that is removed when the object goes out of scope,
// so each test (or each property iteration) cleans up its own files.
class TestDir
{
public:
    TestDir() { Q_ASSERT(m_dir.isValid()); }

    bool isValid() const { return m_dir.isValid(); }
    QString path() const { return m_dir.path(); }
    QString filePath(const QString &name) const { return QDir(m_dir.path()).filePath(name); }

    // Writes `data` to <dir>/<name> and returns the full path (empty on failure).
    QString write(const QString &name, const QByteArray &data) const
    {
        const QString full = filePath(name);
        QFile f(full);
        if (!f.open(QIODevice::WriteOnly)) {
            return QString();
        }
        f.write(data);
        return full;
    }

    QByteArray read(const QString &name) const
    {
        QFile f(filePath(name));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

    // A path inside a directory that does not exist, for unwritable-path tests.
    QString missingPath(const QString &name = QStringLiteral("file.bin")) const
    {
        return QDir(m_dir.path()).filePath(QStringLiteral("no_such_dir/") + name);
    }

private:
    QTemporaryDir m_dir;
};

} // namespace frogtest

#endif // FROG_TESTS_SUPPORT_GENERATORS_H
