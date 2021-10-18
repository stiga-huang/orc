/**
 * Licensed to the Apache Software Foundation (ASF) under one
 * or more contributor license agreements.  See the NOTICE file
 * distributed with this work for additional information
 * regarding copyright ownership.  The ASF licenses this file
 * to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance
 * with the License.  You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "Adaptor.hh"
#include "Compression.hh"
#include "RLEv2.hh"
#include "RLEV2Util.hh"

namespace orc {

unsigned char RleDecoderV2::readByte() {
  if (bufferStart == bufferEnd) {
    int bufferLength;
    const void* bufferPointer;
    if (!inputStream->Next(&bufferPointer, &bufferLength)) {
      throw ParseError("bad read in RleDecoderV2::readByte");
    }
    bufferStart = static_cast<const char*>(bufferPointer);
    bufferEnd = bufferStart + bufferLength;
  }

  unsigned char result = static_cast<unsigned char>(*bufferStart++);
//  std::cout << "readByte: " << std::hex << (uint64_t)result << std::endl;
  return result;
}

int64_t RleDecoderV2::readLongBE(uint64_t bsz) {
  int64_t ret = 0, val;
  uint64_t n = bsz;
  while (n > 0) {
    n--;
    val = readByte();
    ret |= (val << (n * 8));
  }
  return ret;
}

inline int64_t RleDecoderV2::readVslong() {
  return unZigZag(readVulong());
}

uint64_t RleDecoderV2::readVulong() {
  uint64_t ret = 0, b;
  uint64_t offset = 0;
  do {
    b = readByte();
    ret |= (0x7f & b) << offset;
    offset += 7;
  } while (b >= 0x80);
  return ret;
}

void RleDecoderV2::readLongsWithoutNulls(int64_t *data, uint64_t offset, uint64_t len,
                                         uint64_t fbs) {
  // Fallback to the default implementation if values are not aligned with byte boundary.
  if (bitsLeft % fbs != 0) {
    readLongs(data, offset, len, fbs);
    return;
  }
  switch (fbs) {
    case 1:
      unrolledUnpack1(data, offset, len);
      return;
    case 2:
      unrolledUnpack2(data, offset, len);
      return;
    case 4:
      unrolledUnpack4(data, offset, len);
      return;
    case 8:
      unrolledUnpack8(data, offset, len);
      return;
    case 16:
      unrolledUnpack16(data, offset, len);
      return;
    case 24:
      unrolledUnpack24(data, offset, len);
      return;
    case 32:
      unrolledUnpack32(data, offset, len);
      return;
    case 40:
      unrolledUnpack40(data, offset, len);
      return;
    case 48:
      unrolledUnpack48(data, offset, len);
      return;
    case 56:
      unrolledUnpack56(data, offset, len);
      return;
    case 64:
      unrolledUnpack64(data, offset, len);
      return;
    default:
      // Fallback to the default implementation for deprecated bit size.
      readLongs(data, offset, len, fbs);
      return;
  }
}

void RleDecoderV2::unrolledUnpack1(int64_t *data, uint64_t offset, uint64_t len) {
  uint64_t curIdx = offset;
  // Make sure bitsLeft is 0 before the loop.
  while (bitsLeft > 0 && curIdx < offset + len) {
    bitsLeft--;
    data[curIdx++] = (curByte >> bitsLeft) & 1;
  }
  if (curIdx == offset + len) return;

  uint64_t numGroups = (offset + len - curIdx) / 8;
  for (uint64_t i = 0; i < numGroups; ++i) {
    curByte = readByte();
    data[curIdx] = (curByte >> 7) & 1;
    data[curIdx + 1] = (curByte >> 6) & 1;
    data[curIdx + 2] = (curByte >> 5) & 1;
    data[curIdx + 3] = (curByte >> 4) & 1;
    data[curIdx + 4] = (curByte >> 3) & 1;
    data[curIdx + 5] = (curByte >> 2) & 1;
    data[curIdx + 6] = (curByte >> 1) & 1;
    data[curIdx + 7] = curByte & 1;
    curIdx += 8;
  }
  if (curIdx < offset + len) {
    curByte = readByte();
    bitsLeft = 8;
    do {
      bitsLeft--;
      data[curIdx++] = (curByte >> bitsLeft) & 1;
    } while (curIdx < offset + len);
  }
}

void RleDecoderV2::unrolledUnpack2(int64_t *data, uint64_t offset, uint64_t len) {
  uint64_t curIdx = offset;
  // Make sure bitsLeft is 0 before the loop.
  while (bitsLeft > 0 && curIdx < offset + len) {
    bitsLeft -= 2;
    data[curIdx++] = (curByte >> bitsLeft) & 3;
  }
  if (curIdx == offset + len) return;

  uint64_t numGroups = (offset + len - curIdx) / 4;
  for (uint64_t i = 0; i < numGroups; ++i) {
    curByte = readByte();
    data[curIdx] = (curByte >> 6) & 3;
    data[curIdx + 1] = (curByte >> 4) & 3;
    data[curIdx + 2] = (curByte >> 2) & 3;
    data[curIdx + 3] = curByte & 3;
    curIdx += 4;
  }
  if (curIdx < offset + len) {
    curByte = readByte();
    bitsLeft = 8;
    do {
      bitsLeft -= 2;
      data[curIdx++] = (curByte >> bitsLeft) & 3;
    } while (curIdx < offset + len);
  }
}

void RleDecoderV2::unrolledUnpack4(int64_t *data, uint64_t offset, uint64_t len) {
  uint64_t curIdx = offset;
  // Make sure bitsLeft is 0 before the loop.
  while (bitsLeft > 0 && curIdx < offset + len) {
    bitsLeft -= 4;
    data[curIdx++] = (curByte >> bitsLeft) & 15;
  }
  if (curIdx == offset + len) return;

  uint64_t numGroups = (offset + len - curIdx) / 2;
  for (uint64_t i = 0; i < numGroups; ++i) {
    curByte = readByte();
    data[curIdx] = (curByte >> 4) & 15;
    data[curIdx + 1] = curByte & 15;
    curIdx += 2;
  }
  if (curIdx < offset + len) {
    curByte = readByte();
    bitsLeft = 8;
    do {
      bitsLeft -= 4;
      data[curIdx++] = (curByte >> bitsLeft) & 15;
    } while (curIdx < offset + len);
  }
}

void RleDecoderV2::unrolledUnpack8(int64_t *data, uint64_t offset, uint64_t len) {
  uint64_t curIdx = offset;
  if (bitsLeft > 0 && curIdx < offset + len) {
    data[curIdx++] = curByte;
  }
  uint64_t numGroups = (offset + len - curIdx) / 8;
  for (uint64_t i = 0; i < numGroups; ++i) {
    unsigned char b0 = readByte();
    unsigned char b1 = readByte();
    unsigned char b2 = readByte();
    unsigned char b3 = readByte();
    unsigned char b4 = readByte();
    unsigned char b5 = readByte();
    unsigned char b6 = readByte();
    unsigned char b7 = readByte();
    data[curIdx] = b0;
    data[curIdx + 1] = b1;
    data[curIdx + 2] = b2;
    data[curIdx + 3] = b3;
    data[curIdx + 4] = b4;
    data[curIdx + 5] = b5;
    data[curIdx + 6] = b6;
    data[curIdx + 7] = b7;
    curIdx += 8;
  }
  for (; curIdx < offset + len; ++curIdx) {
    data[curIdx] = readByte();
  }
  bitsLeft = 0;
}

void RleDecoderV2::unrolledUnpack16(int64_t *data, uint64_t offset, uint64_t len) {
  uint64_t curIdx = offset;
  if (bitsLeft > 0 && curIdx < offset + len) {
    data[curIdx++] = (curByte << 8) | readByte();
  }
  uint64_t numGroups = (offset + len - curIdx) / 8;
  for (uint64_t i = 0; i < numGroups; ++i) {
    unsigned char b0 = readByte();
    unsigned char b1 = readByte();
    unsigned char b2 = readByte();
    unsigned char b3 = readByte();
    unsigned char b4 = readByte();
    unsigned char b5 = readByte();
    unsigned char b6 = readByte();
    unsigned char b7 = readByte();
    unsigned char b8 = readByte();
    unsigned char b9 = readByte();
    unsigned char b10 = readByte();
    unsigned char b11 = readByte();
    unsigned char b12 = readByte();
    unsigned char b13 = readByte();
    unsigned char b14 = readByte();
    unsigned char b15 = readByte();
    data[curIdx] = (b0 << 8) | b1;
    data[curIdx + 1] = (b2 << 8) | b3;
    data[curIdx + 2] = (b4 << 8) | b5;
    data[curIdx + 3] = (b6 << 8) | b7;
    data[curIdx + 4] = (b8 << 8) | b9;
    data[curIdx + 5] = (b10 << 8) | b11;
    data[curIdx + 6] = (b12 << 8) | b13;
    data[curIdx + 7] = (b14 << 8) | b15;
    curIdx += 8;
  }
  for (; curIdx < offset + len; ++curIdx) {
    unsigned char b0 = readByte();
    unsigned char b1 = readByte();
    data[curIdx] = (b0 << 8) | b1;
  }
}

void RleDecoderV2::unrolledUnpack24(int64_t *data, uint64_t offset, uint64_t len) {
  uint64_t curIdx = offset;
  if (bitsLeft > 0 && curIdx < offset + len) {
    uint64_t b0 = curByte;
    uint64_t b1 = readByte();
    uint64_t b2 = readByte();
    data[curIdx++] = static_cast<int64_t>((b0 << 16) | (b1 << 8) | b2);
  }
  while (curIdx < offset + len) {
    uint64_t b0 = readByte();
    uint64_t b1 = readByte();
    uint64_t b2 = readByte();
    data[curIdx++] = static_cast<int64_t>((b0 << 16) | (b1 << 8) | b2);
  }
}

void RleDecoderV2::unrolledUnpack32(int64_t *data, uint64_t offset, uint64_t len) {
  uint64_t curIdx = offset;
  if (bitsLeft > 0 && curIdx < offset + len) {
    uint64_t b0 = curByte;
    uint64_t b1 = readByte();
    uint64_t b2 = readByte();
    uint64_t b3 = readByte();
    data[curIdx++] = static_cast<int64_t>((b0 << 24) | (b1 << 16) | (b2 << 8) | b3);
  }
  while (curIdx < offset + len) {
    uint64_t b0 = readByte();
    uint64_t b1 = readByte();
    uint64_t b2 = readByte();
    uint64_t b3 = readByte();
    data[curIdx++] = static_cast<int64_t>((b0 << 24) | (b1 << 16) | (b2 << 8) | b3);
  }
}

void RleDecoderV2::unrolledUnpack40(int64_t *data, uint64_t offset, uint64_t len) {
  uint64_t curIdx = offset;
  if (bitsLeft > 0 && curIdx < offset + len) {
    uint64_t b0 = curByte;
    uint64_t b1 = readByte();
    uint64_t b2 = readByte();
    uint64_t b3 = readByte();
    uint64_t b4 = readByte();
    data[curIdx++] = static_cast<int64_t>((b0 << 32) | (b1 << 24) | (b2 << 16) | (b3 << 8) | b4);
  }
  while (curIdx < offset + len) {
    uint64_t b0 = readByte();
    uint64_t b1 = readByte();
    uint64_t b2 = readByte();
    uint64_t b3 = readByte();
    uint64_t b4 = readByte();
    data[curIdx++] = static_cast<int64_t>((b0 << 32) | (b1 << 24) | (b2 << 16) | (b3 << 8) | b4);
  }
}

void RleDecoderV2::unrolledUnpack48(int64_t *data, uint64_t offset, uint64_t len) {
  uint64_t curIdx = offset;
  if (bitsLeft > 0 && curIdx < offset + len) {
    uint64_t b0 = curByte;
    uint64_t b1 = readByte();
    uint64_t b2 = readByte();
    uint64_t b3 = readByte();
    uint64_t b4 = readByte();
    uint64_t b5 = readByte();
    data[curIdx++] = static_cast<int64_t>((b0 << 40) | (b1 << 32) | (b2 << 24) | (b3 << 16) | (b4 << 8) | b5);
  }
  while (curIdx < offset + len) {
    uint64_t b0 = readByte();
    uint64_t b1 = readByte();
    uint64_t b2 = readByte();
    uint64_t b3 = readByte();
    uint64_t b4 = readByte();
    uint64_t b5 = readByte();
    data[curIdx++] = static_cast<int64_t>((b0 << 40) | (b1 << 32) | (b2 << 24) | (b3 << 16) | (b4 << 8) | b5);
  }
}

void RleDecoderV2::unrolledUnpack56(int64_t *data, uint64_t offset, uint64_t len) {
  uint64_t curIdx = offset;
  if (bitsLeft > 0 && curIdx < offset + len) {
    uint64_t b0 = curByte;
    uint64_t b1 = readByte();
    uint64_t b2 = readByte();
    uint64_t b3 = readByte();
    uint64_t b4 = readByte();
    uint64_t b5 = readByte();
    uint64_t b6 = readByte();
    data[curIdx++] = static_cast<int64_t>((b0 << 48) | (b1 << 40) | (b2 << 32) | (b3 << 24) | (b4 << 16) | (b5 << 8) | b6);
  }
  while (curIdx < offset + len) {
    uint64_t b0 = readByte();
    uint64_t b1 = readByte();
    uint64_t b2 = readByte();
    uint64_t b3 = readByte();
    uint64_t b4 = readByte();
    uint64_t b5 = readByte();
    uint64_t b6 = readByte();
    data[curIdx++] = static_cast<int64_t>((b0 << 48) | (b1 << 40) | (b2 << 32) | (b3 << 24) | (b4 << 16) | (b5 << 8) | b6);
  }
}

void RleDecoderV2::unrolledUnpack64(int64_t *data, uint64_t offset, uint64_t len) {
  uint64_t curIdx = offset;
  if (bitsLeft > 0 && curIdx < offset + len) {
    uint64_t b0 = curByte;
    uint64_t b1 = readByte();
    uint64_t b2 = readByte();
    uint64_t b3 = readByte();
    uint64_t b4 = readByte();
    uint64_t b5 = readByte();
    uint64_t b6 = readByte();
    uint64_t b7 = readByte();
    data[curIdx++] = static_cast<int64_t>((b0 << 56) | (b1 << 48) | (b2 << 40) | (b3 << 32) | (b4 << 24) | (b5 << 16) | (b6 << 8) | b7);
  }
  while (curIdx < offset + len) {
    uint64_t b0 = readByte();
    uint64_t b1 = readByte();
    uint64_t b2 = readByte();
    uint64_t b3 = readByte();
    uint64_t b4 = readByte();
    uint64_t b5 = readByte();
    uint64_t b6 = readByte();
    uint64_t b7 = readByte();
    data[curIdx++] = static_cast<int64_t>((b0 << 56) | (b1 << 48) | (b2 << 40) | (b3 << 32) | (b4 << 24) | (b5 << 16) | (b6 << 8) | b7);
  }
}

uint64_t RleDecoderV2::readLongs(int64_t *data, uint64_t offset, uint64_t len,
                                 uint64_t fbs, const char* notNull) {
  uint64_t ret = 0;

  // TODO: unroll to improve performance
  for (uint64_t i = offset; i < (offset + len); i++) {
    // skip null positions
    if (notNull && !notNull[i]) {
      continue;
    }
    uint64_t result = 0;
    uint64_t bitsLeftToRead = fbs;
    while (bitsLeftToRead > bitsLeft) {
      result <<= bitsLeft;
      result |= curByte & ((1 << bitsLeft) - 1);
      bitsLeftToRead -= bitsLeft;
      curByte = readByte();
      bitsLeft = 8;
    }

    // handle the left over bits
    if (bitsLeftToRead > 0) {
      result <<= bitsLeftToRead;
      bitsLeft -= static_cast<uint32_t>(bitsLeftToRead);
      result |= (curByte >> bitsLeft) & ((1 << bitsLeftToRead) - 1);
      //std::cout << "result=" << result << ", curByte=" << curByte << ", bitsLeft=" << bitsLeft << std::endl;
    }
    data[i] = static_cast<int64_t>(result);
    ++ret;
  }
  return ret;
}

RleDecoderV2::RleDecoderV2(std::unique_ptr<SeekableInputStream> input,
                           bool _isSigned, MemoryPool& pool
                           ): inputStream(std::move(input)),
                              isSigned(_isSigned),
                              firstByte(0),
                              runLength(0),
                              runRead(0),
                              bufferStart(nullptr),
                              bufferEnd(bufferStart),
                              deltaBase(0),
                              byteSize(0),
                              firstValue(0),
                              prevValue(0),
                              bitSize(0),
                              bitsLeft(0),
                              curByte(0),
                              patchBitSize(0),
                              unpackedIdx(0),
                              patchIdx(0),
                              base(0),
                              curGap(0),
                              curPatch(0),
                              patchMask(0),
                              actualGap(0),
                              unpacked(pool, 0),
                              unpackedPatch(pool, 0) {
  // PASS
}

void RleDecoderV2::seek(PositionProvider& location) {
  // move the input stream
  inputStream->seek(location);
  // clear state
  bufferEnd = bufferStart = nullptr;
  runRead = runLength = 0;
  // skip ahead the given number of records
  skip(location.next());
}

void RleDecoderV2::skip(uint64_t numValues) {
  // simple for now, until perf tests indicate something encoding specific is
  // needed
  const uint64_t N = 64;
  int64_t dummy[N];

  while (numValues) {
    uint64_t nRead = std::min(N, numValues);
    next(dummy, nRead, nullptr);
    numValues -= nRead;
  }
}

void RleDecoderV2::next(int64_t* const data,
                        const uint64_t numValues,
                        const char* const notNull) {
  uint64_t nRead = 0;

  while (nRead < numValues) {
    // Skip any nulls before attempting to read first byte.
    while (notNull && !notNull[nRead]) {
      if (++nRead == numValues) {
        return; // ended with null values
      }
    }

    if (runRead == runLength) {
      resetRun();
      firstByte = readByte();
    }

    uint64_t offset = nRead, length = numValues - nRead;

    EncodingType enc = static_cast<EncodingType>
        ((firstByte >> 6) & 0x03);
    switch(static_cast<int64_t>(enc)) {
    case SHORT_REPEAT:
      nRead += nextShortRepeats(data, offset, length, notNull);
      break;
    case DIRECT:
      nRead += nextDirect(data, offset, length, notNull);
      break;
    case PATCHED_BASE:
      nRead += nextPatched(data, offset, length, notNull);
      break;
    case DELTA:
      nRead += nextDelta(data, offset, length, notNull);
      break;
    default:
      throw ParseError("unknown encoding");
    }
  }
}

uint64_t RleDecoderV2::nextShortRepeats(int64_t* const data,
                                        uint64_t offset,
                                        uint64_t numValues,
                                        const char* const notNull) {
  if (runRead == runLength) {
    // extract the number of fixed bytes
    byteSize = (firstByte >> 3) & 0x07;
    byteSize += 1;

    runLength = firstByte & 0x07;
    // run lengths values are stored only after MIN_REPEAT value is met
    runLength += MIN_REPEAT;
    runRead = 0;

    // read the repeated value which is store using fixed bytes
    firstValue = readLongBE(byteSize);

    if (isSigned) {
      firstValue = unZigZag(static_cast<uint64_t>(firstValue));
    }
  }

  uint64_t nRead = std::min(runLength - runRead, numValues);

  if (notNull) {
    for(uint64_t pos = offset; pos < offset + nRead; ++pos) {
      if (notNull[pos]) {
        data[pos] = firstValue;
        ++runRead;
      }
    }
  } else {
    for(uint64_t pos = offset; pos < offset + nRead; ++pos) {
      data[pos] = firstValue;
      ++runRead;
    }
  }

  return nRead;
}

uint64_t RleDecoderV2::nextDirect(int64_t* const data,
                                  uint64_t offset,
                                  uint64_t numValues,
                                  const char* const notNull) {
  if (runRead == runLength) {
    // extract the number of fixed bits
    unsigned char fbo = (firstByte >> 1) & 0x1f;
    bitSize = decodeBitWidth(fbo);

    // extract the run length
    runLength = static_cast<uint64_t>(firstByte & 0x01) << 8;
    runLength |= readByte();
    // runs are one off
    runLength += 1;
    runRead = 0;
  }

  uint64_t nRead = std::min(runLength - runRead, numValues);

//  runRead += readLongs(data, offset, nRead, bitSize, notNull);
  if (notNull) {
    runRead += readLongs(data, offset, nRead, bitSize, notNull);
  } else {
    //std::cout << bitSize << std::endl;
    readLongsWithoutNulls(data, offset, nRead, bitSize);
    runRead += nRead;
  }
//  std::cout << "Before unzigzag";
//  for (uint64_t i = 0; i < nRead; ++i) {
//    std::cout << ' ' << data[i];
//  }

  if (isSigned) {
    if (notNull) {
      for (uint64_t pos = offset; pos < offset + nRead; ++pos) {
        if (notNull[pos]) {
          data[pos] = unZigZag(static_cast<uint64_t>(data[pos]));
        }
      }
    } else {
      for (uint64_t pos = offset; pos < offset + nRead; ++pos) {
        data[pos] = unZigZag(static_cast<uint64_t>(data[pos]));
      }
    }
//    std::cout << "After unzigzag";
//    for (uint64_t i = 0; i < nRead; ++i) {
//      std::cout << ' ' << data[i];
//    }
//    std::cout << std::endl;
  }

  return nRead;
}

uint64_t RleDecoderV2::nextPatched(int64_t* const data,
                                   uint64_t offset,
                                   uint64_t numValues,
                                   const char* const notNull) {
  if (runRead == runLength) {
    // extract the number of fixed bits
    unsigned char fbo = (firstByte >> 1) & 0x1f;
    bitSize = decodeBitWidth(fbo);

    // extract the run length
    runLength = static_cast<uint64_t>(firstByte & 0x01) << 8;
    runLength |= readByte();
    // runs are one off
    runLength += 1;
    runRead = 0;

    // extract the number of bytes occupied by base
    uint64_t thirdByte = readByte();
    byteSize = (thirdByte >> 5) & 0x07;
    // base width is one off
    byteSize += 1;

    // extract patch width
    uint32_t pwo = thirdByte & 0x1f;
    patchBitSize = decodeBitWidth(pwo);

    // read fourth byte and extract patch gap width
    uint64_t fourthByte = readByte();
    uint32_t pgw = (fourthByte >> 5) & 0x07;
    // patch gap width is one off
    pgw += 1;

    // extract the length of the patch list
    size_t pl = fourthByte & 0x1f;
    if (pl == 0) {
      throw ParseError("Corrupt PATCHED_BASE encoded data (pl==0)!");
    }

    // read the next base width number of bytes to extract base value
    base = readLongBE(byteSize);
    int64_t mask = (static_cast<int64_t>(1) << ((byteSize * 8) - 1));
    // if mask of base value is 1 then base is negative value else positive
    if ((base & mask) != 0) {
      base = base & ~mask;
      base = -base;
    }

    // TODO: something more efficient than resize
    unpacked.resize(runLength);
    unpackedIdx = 0;
    readLongs(unpacked.data(), 0, runLength, bitSize);
    // any remaining bits are thrown out
    resetReadLongs();

    // TODO: something more efficient than resize
    unpackedPatch.resize(pl);
    patchIdx = 0;
    // TODO: Skip corrupt?
    //    if ((patchBitSize + pgw) > 64 && !skipCorrupt) {
    if ((patchBitSize + pgw) > 64) {
      throw ParseError("Corrupt PATCHED_BASE encoded data "
                       "(patchBitSize + pgw > 64)!");
    }
    uint32_t cfb = getClosestFixedBits(patchBitSize + pgw);
    readLongs(unpackedPatch.data(), 0, pl, cfb);
    // any remaining bits are thrown out
    resetReadLongs();

    // apply the patch directly when decoding the packed data
    patchMask = ((static_cast<int64_t>(1) << patchBitSize) - 1);

    adjustGapAndPatch();
  }

  uint64_t nRead = std::min(runLength - runRead, numValues);

  for(uint64_t pos = offset; pos < offset + nRead; ++pos) {
    // skip null positions
    if (notNull && !notNull[pos]) {
      continue;
    }
    if (static_cast<int64_t>(unpackedIdx) != actualGap) {
      // no patching required. add base to unpacked value to get final value
      data[pos] = base + unpacked[unpackedIdx];
    } else {
      // extract the patch value
      int64_t patchedVal = unpacked[unpackedIdx] | (curPatch << bitSize);

      // add base to patched value
      data[pos] = base + patchedVal;

      // increment the patch to point to next entry in patch list
      ++patchIdx;

      if (patchIdx < unpackedPatch.size()) {
        adjustGapAndPatch();

        // next gap is relative to the current gap
        actualGap += unpackedIdx;
      }
    }

    ++runRead;
    ++unpackedIdx;
  }

  return nRead;
}

uint64_t RleDecoderV2::nextDelta(int64_t* const data,
                                 uint64_t offset,
                                 uint64_t numValues,
                                 const char* const notNull) {
  if (runRead == runLength) {
    // extract the number of fixed bits
    unsigned char fbo = (firstByte >> 1) & 0x1f;
    if (fbo != 0) {
      bitSize = decodeBitWidth(fbo);
    } else {
      bitSize = 0;
    }

    // extract the run length
    runLength = static_cast<uint64_t>(firstByte & 0x01) << 8;
    runLength |= readByte();
    ++runLength; // account for first value
    runRead = deltaBase = 0;

    // read the first value stored as vint
    if (isSigned) {
      firstValue = static_cast<int64_t>(readVslong());
    } else {
      firstValue = static_cast<int64_t>(readVulong());
    }

    prevValue = firstValue;

    // read the fixed delta value stored as vint (deltas can be negative even
    // if all number are positive)
    deltaBase = static_cast<int64_t>(readVslong());
  }

  uint64_t nRead = std::min(runLength - runRead, numValues);

  uint64_t pos = offset;
  for ( ; pos < offset + nRead; ++pos) {
    // skip null positions
    if (!notNull || notNull[pos]) break;
  }
  if (runRead == 0 && pos < offset + nRead) {
    data[pos++] = firstValue;
    ++runRead;
  }

  if (bitSize == 0) {
    // add fixed deltas to adjacent values
    for ( ; pos < offset + nRead; ++pos) {
      // skip null positions
      if (notNull && !notNull[pos]) {
        continue;
      }
      prevValue = data[pos] = prevValue + deltaBase;
      ++runRead;
    }
  } else {
    for ( ; pos < offset + nRead; ++pos) {
      // skip null positions
      if (!notNull || notNull[pos]) break;
    }
    if (runRead < 2 && pos < offset + nRead) {
      // add delta base and first value
      prevValue = data[pos++] = firstValue + deltaBase;
      ++runRead;
    }

    // write the unpacked values, add it to previous value and store final
    // value to result buffer. if the delta base value is negative then it
    // is a decreasing sequence else an increasing sequence
    uint64_t remaining = (offset + nRead) - pos;
    runRead += readLongs(data, pos, remaining, bitSize, notNull);

    if (deltaBase < 0) {
      for ( ; pos < offset + nRead; ++pos) {
        // skip null positions
        if (notNull && !notNull[pos]) {
          continue;
        }
        prevValue = data[pos] = prevValue - data[pos];
      }
    } else {
      for ( ; pos < offset + nRead; ++pos) {
        // skip null positions
        if (notNull && !notNull[pos]) {
          continue;
        }
        prevValue = data[pos] = prevValue + data[pos];
      }
    }
  }
  return nRead;
}

}  // namespace orc
