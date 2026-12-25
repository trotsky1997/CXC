// SPDX-License-Identifier: Apache-2.0
template<class T> int answer(T value) { return 7; }
int main() {
    int owner=7;
    return answer<int*>(&owner);
}
