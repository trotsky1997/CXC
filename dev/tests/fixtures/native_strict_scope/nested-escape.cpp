// SPDX-License-Identifier: Apache-2.0
const int& invalid() {
    {
        const int owner=7;
        const int& view=owner;
        return view;
    }
}
