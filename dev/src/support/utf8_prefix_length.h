#pragma once

// Read a bounded, initialized lexical four-byte snapshot. `available`
// is the actual count of source bytes copied (0..4). The remaining
// initialized cells are never treated as input. This is a read-only view,
// not a promise about an arbitrary pointer or dynamically owned string.
inline unsigned utf8_prefix_length(const unsigned char (&bytes)[4], unsigned available) {
    if (available == 0u || available > 4u) return 0u;
    const int first = bytes[0];
    if (first < 0x80) return 1u;
    if (first < 0xc2 || first > 0xf4 || available < 2u) return 0u;
    const int second = bytes[1];
    if (second < 0x80 || second > 0xbf) return 0u;
    if (first < 0xe0) return 2u;
    if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second >= 0xa0) ||
        (first == 0xf0 && second < 0x90) || (first == 0xf4 && second >= 0x90) || available < 3u) return 0u;
    const int third = bytes[2];
    if (third < 0x80 || third > 0xbf) return 0u;
    if (first < 0xf0) return 3u;
    if (available < 4u) return 0u;
    const int fourth = bytes[3];
    if (fourth < 0x80 || fourth > 0xbf) return 0u;
    return 4u;
}
