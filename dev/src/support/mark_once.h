#pragma once

// A duplicate qualifier is left marked; only the first observation
// performs the false-to-true transition.
inline bool mark_once(bool& seen)
{
    if(seen)
        return false;
    seen=true;
    return true;
}
