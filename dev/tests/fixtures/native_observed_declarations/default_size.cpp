// SPDX-License-Identifier: Apache-2.0
struct Shape { unsigned value; };
int width(int v = sizeof(Shape)) { return v; }
int main() { return width() + width(38); }
