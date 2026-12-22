#include "huffmandecoding.h"

#include <QFile>

namespace {
const size_t kMaxNameLength = 4096;

/**
 * Names must not be able to escape the destination directory.
 */
bool isSafeName(const string &name) {
  if (name.empty() || name.size() > kMaxNameLength) {
    return false;
  }
  if (name.find('/') != string::npos || name.find('\\') != string::npos) {
    return false;
  }
  if (name.find("..") != string::npos) {
    return false;
  }
  return true;
}
} // namespace

/**
 * Empty constructor
 */
HuffmanDecoding::HuffmanDecoding() {
  // Empty constructor
}

/**
 * Reader, to read one bit from the stream.
 * @param infile stream of files to be read
 * @param bit_pos position of the next bit in temp_char (0 = need a new byte)
 * @param temp_char current byte
 * @return 0 or 1, or 2 when the stream has no more data
 */
unsigned char HuffmanDecoding::huffman_read(ifstream &infile, int &bit_pos,
                                            unsigned char &temp_char) {
  if (bit_pos == 0) {
    char b;
    if (!infile.get(b)) {
      return 2;
    }
    temp_char = static_cast<unsigned char>(b);
  }
  unsigned char c = (temp_char >> (7 - bit_pos)) & 1;
  bit_pos = (bit_pos + 1) % 8;
  return c;
}

/**
 * decoder is main process to do decompressing
 * there is also event emitter
 */
void HuffmanDecoding::decoder() {
  QElapsedTimer timer;
  timer.start();
  tempsize = 0;
  activefile = "";

  string ifile = ifi.toStdString();

  // membuka input file;
  ifstream infile(ifile.c_str(), ios::in | ios::binary);

  if (!infile) {
    emit errorOccurred(tr("Cannot open archive : %1").arg(ifi));
    emit setEnabled(true);
    return;
  }

  char cc;
  if (!infile.get(cc)) {
    emit errorOccurred(tr("Invalid archive : %1").arg(ifi));
    emit setEnabled(true);
    return;
  }
  int number_of_file = static_cast<unsigned char>(cc);
  int proccess = 0;

  for (int fileIndex = 0; fileIndex < number_of_file; ++fileIndex) {
    string ofile = directory.toStdString();
    ofile.append("/");
    QString ofileQ;
    bool outputCreated = false;

    // Reports a failure, removes partial output and re-enables the UI.
    auto fail = [&](const QString &message) {
      if (outputCreated) {
        QFile::remove(ofileQ);
      }
      emit errorOccurred(message);
      emit setEnabled(true);
    };

    // name: '\' chars '\'
    if (!infile.get(cc) || cc != '\\') {
      fail(tr("Invalid archive : %1").arg(ifi));
      return;
    }
    string name;
    bool terminated = false;
    while (infile.get(cc)) {
      if (cc == '\\') {
        terminated = true;
        break;
      }
      name += cc;
      if (name.size() > kMaxNameLength) {
        break;
      }
    }
    if (!terminated || !isSafeName(name)) {
      fail(tr("Invalid file name in archive : %1").arg(ifi));
      return;
    }
    ofile += name;
    ofileQ = QString::fromStdString(ofile);

    emit progressChanged(ofileQ);

    // frequency table: 256 x big-endian uint32
    unsigned int f[256];
    for (int i = 0; i < 256; ++i) {
      f[i] = 0;
      for (int k = 0; k < 4; ++k) {
        if (!infile.get(cc)) {
          fail(tr("Archive is truncated : %1").arg(ifi));
          return;
        }
        f[i] = (f[i] << 8) | static_cast<unsigned char>(cc);
      }
    }

    int leaves = 0;
    int onlyChar = 0;
    for (int i = 0; i < 256; ++i) {
      if (f[i] > 0) {
        ++leaves;
        onlyChar = i;
      }
    }

    ofstream outfile(ofile.c_str(), ios::out | ios::binary);
    if (!outfile) {
      fail(tr("Cannot open output file : %1").arg(ofileQ));
      return;
    }
    outputCreated = true;

    if (leaves == 1) {
      // single distinct byte: no bits are stored
      const char c = static_cast<char>(onlyChar);
      for (unsigned int n = f[onlyChar]; n > 0; --n) {
        outfile.put(c);
      }
    } else if (leaves > 1) {
      // re-construct the Huffman tree
      Queue<Tree> q(3); // use a 3-(priority)heap (again)
      Tree *t1;
      Tree *t2;
      Tree *t_temp;

      for (int i = 0; i < 256; ++i) {
        if (f[i] > 0) {
          t1 = new Tree;
          (*t1).set_freq(f[i]);
          (*t1).set_char(static_cast<unsigned char>(i));
          q.push(t1);
        }
      }

      do {
        t1 = q.pop();
        if (!q.isEmpty()) {
          t2 = q.pop();
          t_temp = new Tree;
          (*t_temp).set_freq((*t1).get_freq() + (*t2).get_freq());
          (*t_temp).set_left((*t1).get_root());
          (*t_temp).set_right((*t2).get_root());
          q.push(t_temp);
        }
      } while (!q.isEmpty());

      unsigned int total_chars = (*t1).get_freq();
      int bit = 0;
      unsigned char cs = 0;
      bool ok = true;
      while (total_chars > 0 && ok) {
        auto *node = (*t1).get_root();
        while (node->left || node->right) {
          unsigned char b = huffman_read(infile, bit, cs);
          if (b > 1) {
            ok = false;
            break;
          }
          node = b == 0 ? node->left : node->right;
        }
        if (!ok) {
          break;
        }
        outfile.put(static_cast<char>(node->ch));
        total_chars -= 1;
      }
      delete t1; // frees every node of the tree
      if (!ok) {
        outfile.close();
        fail(tr("Archive is truncated : %1").arg(ifi));
        return;
      }
    }

    outfile.close();
    if (outfile.fail()) {
      fail(tr("Cannot write output file : %1").arg(ofileQ));
      return;
    }

    QFileInfo temp(ofileQ);
    tempsize = tempsize + temp.size();
    emit progressChanged(tr("Extract %1 finished").arg(ofileQ));
    emit progressChanged(tr("Size : %1 byte ").arg(temp.size()));
    emit progressCounted(100 * proccess / number_of_file);
    proccess += 1;
  }
  // end of read decode file
  infile.close();
  int time = timer.elapsed();
  emit progressChanged(tr("Result : "));
  emit progressChanged(tr("File Resource : %1").arg(ifi));
  emit progressChanged(tr("Destination directory : %1").arg(directory));
  QFileInfo temp(ifi);
  emit progressChanged(tr("Resource Size : %1 byte").arg(temp.size()));
  emit progressChanged(tr("Total Extracted Size : %1 byte").arg(tempsize));
  emit progressChanged(tr("Time elapsed : %1 ms").arg(time));
  emit progressCounted(100);
  emit progressChanged(tr("Extract Success"));
  emit setEnabled(true);
}
