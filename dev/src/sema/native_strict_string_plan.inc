// SPDX-License-Identifier: Apache-2.0
// The narrow character specialization is an inline declaration family.
// Match overloaded declarations by position and semantic signature. Calls
// use declaration slots, never token offsets, path names or symbol names.
// Repeated targets are intentional. Reconcile raw observations before the
// one-demand-per-target representation loses their multiplicity.
    struct StringPlan {
        enum Arg {End, Void, Size, Char, Bool, Int, Null, Owner, Heap, View,
                  Ref, ConstRef, Chars, Data, Read, Write, Rvalue, HeapRef, Input, SourceRef};
        enum Flag {Constructor=1, Convert=2, Static=4, NoThrow=8, ReadOnly=16, Explicit=32};
        struct Row {
            unsigned slot,flags,defaults,statements;
            Arg types[5]; // result, then up to four parameters
            unsigned calls[8];
        };
        // External slots refer to bindings in three separately validated
        // records. The remaining targets have their own identity checks.
        enum Target {
            StoreBase=145, ViewBase=177, TraitsBase=242,
            StoreCreate=StoreBase+10,
            StoreMoveConstruct=StoreBase+14,
            StoreMoveAssign=StoreBase+15,
            StoreSize=StoreBase+17,
            StoreCapacity=StoreBase+18,
            StoreLimit=StoreBase+19,
            StoreEmpty=StoreBase+20,
            StoreData=StoreBase+21,
            StoreReadData=StoreBase+22,
            StoreCStr=StoreBase+23,
            StoreTryReserve=StoreBase+24,
            StoreTryAssign=StoreBase+25,
            StoreTryAppend=StoreBase+26,
            StoreTryReplaceFrom=StoreBase+27,
            StoreTryResize=StoreBase+28,
            StoreTryPushBack=StoreBase+29,
            StoreClear=StoreBase+30,
            StoreTryAssignFrom=StoreBase+31,
            ViewRange=ViewBase+20,
            ViewText=ViewBase+21,
            ViewData=ViewBase+23,
            ViewSize=ViewBase+24,
            ViewCompare40=ViewBase+40,
            ViewCompare41=ViewBase+41,
            ViewStartsWith=ViewBase+45,
            ViewEndsWith=ViewBase+48,
            ViewFindFirstOf=ViewBase+53,
            ViewFindLastOf=ViewBase+54,
            ViewFindLastNotOf=ViewBase+55,
            ViewFindFirstNotOf=ViewBase+56,
            ViewFind=ViewBase+59,
            ViewRfind=ViewBase+64,
            TraitsEq=TraitsBase+3,
            TraitsCompare=TraitsBase+5,
            TraitsLength=TraitsBase+6,
            TraitsFind=TraitsBase+7,
            CopyView=250, DefaultAllocator, MoveStore, ThrowFailure, Trap, Count
        };
        static const Row* rows() {
            static constexpr Row plan[]={
                // require
                {17,Static,0,1,{Void,Bool},{Trap}},
                // checked_length
                {18,Static,0,2,{Size,Chars},{17,TraitsLength}},
                // slice
                {19,ReadOnly,0,3,{Size,Size,Size},{44,17,44}},
                // find_last_matching_set
                {20,NoThrow|ReadOnly,0,6,{Size,Chars,Size,Size,Bool},{17,48,44,44,42,TraitsFind}},
                // compare_ranges
                {21,Static,0,4,{Int,Chars,Size,Chars,Size},{TraitsCompare}},
                // <constructor>
                {23,Constructor|NoThrow,0,0,{Void},{StoreCreate}},
                {24,Constructor|Explicit,2,0,{Void,View,HeapRef},{ViewData,ViewSize,27}},
                // operator <conversion>
                {25,Convert|NoThrow|ReadOnly,0,1,{View},{42,44,ViewRange}},
                // <constructor>
                {26,Constructor|NoThrow|Explicit,0,0,{Void,HeapRef},{23}},
                {27,Constructor,4,1,{Void,Chars,Size,HeapRef},{23,78}},
                {28,Constructor,2,0,{Void,Chars,HeapRef},{18,27}},
                {29,Constructor,0,0,{Void,Null},{}},
                {30,Constructor,4,1,{Void,Input,Input,HeapRef},{}},
                {31,Constructor,4,1,{Void,Size,Char,HeapRef},{23,73}},
                {32,Constructor,0,1,{Void,Read},{23,StoreTryAssignFrom,ThrowFailure}},
                {33,Constructor|NoThrow,0,0,{Void,Rvalue},{MoveStore,StoreMoveConstruct}},
                {34,Constructor,12,2,{Void,Read,Size,Size,HeapRef},{23,19,42,78}},
                // operator=
                {35,0,0,2,{Write,Read},{StoreTryAssignFrom,ThrowFailure}},
                {36,NoThrow,0,2,{Write,Rvalue},{MoveStore,StoreMoveAssign}},
                {37,0,0,1,{Write,Chars},{18,78}},
                {38,0,0,1,{Write,SourceRef},{}},
                {39,0,0,1,{Write,Char},{84}},
                // get_allocator
                {40,NoThrow|ReadOnly,0,1,{Heap},{DefaultAllocator}},
                // data
                {41,NoThrow,0,1,{Data},{StoreData}},
                {42,NoThrow|ReadOnly,0,1,{Chars},{StoreReadData}},
                // c_str
                {43,NoThrow|ReadOnly,0,1,{Chars},{StoreCStr}},
                // size
                {44,NoThrow|ReadOnly,0,1,{Size},{StoreSize}},
                // length
                {45,NoThrow|ReadOnly,0,1,{Size},{44}},
                // capacity
                {46,NoThrow|ReadOnly,0,1,{Size},{StoreCapacity}},
                // max_size
                {47,NoThrow|ReadOnly,0,1,{Size},{StoreLimit}},
                // empty
                {48,NoThrow|ReadOnly,0,1,{Bool},{StoreEmpty}},
                // starts_with
                {49,NoThrow|ReadOnly,0,1,{Bool,Char},{48,42}},
                {50,ReadOnly,0,4,{Bool,Chars},{17,44,42}},
                {51,NoThrow|ReadOnly,0,1,{Bool,View},{42,44,ViewRange,CopyView,ViewStartsWith}},
                // ends_with
                {52,NoThrow|ReadOnly,0,1,{Bool,Char},{48,42,44}},
                {53,NoThrow|ReadOnly,0,1,{Bool,View},{42,44,ViewRange,CopyView,ViewEndsWith}},
                {54,ReadOnly,0,1,{Bool,Chars},{ViewText,53}},
                // contains
                {55,NoThrow|ReadOnly,0,1,{Bool,Char},{119}},
                {56,NoThrow|ReadOnly,0,1,{Bool,View},{ViewData,ViewSize,115}},
                {57,ReadOnly,0,1,{Bool,Chars},{116}},
                // begin
                {58,NoThrow,0,1,{Data},{41}},
                {59,NoThrow|ReadOnly,0,1,{Chars},{42}},
                // end
                {60,NoThrow,0,1,{Data},{41,44}},
                {61,NoThrow|ReadOnly,0,1,{Chars},{42,44}},
                // cbegin
                {62,NoThrow|ReadOnly,0,1,{Chars},{59}},
                // cend
                {63,NoThrow|ReadOnly,0,1,{Chars},{61}},
                // operator[
                {64,0,0,2,{Ref,Size},{44,17,41}},
                {65,ReadOnly,0,2,{ConstRef,Size},{44,17,42}},
                // at
                {66,0,0,2,{Ref,Size},{44,17,41}},
                {67,ReadOnly,0,2,{ConstRef,Size},{44,17,42}},
                // front
                {68,0,0,1,{Ref},{66}},
                {69,ReadOnly,0,1,{ConstRef},{67}},
                // back
                {70,0,0,2,{Ref},{48,17,41,44}},
                {71,ReadOnly,0,2,{ConstRef},{48,17,42,44}},
                // reserve
                {72,0,0,1,{Void,Size},{StoreTryReserve,17}},
                // resize
                {73,0,2,1,{Void,Size,Char},{StoreTryResize,17}},
                // clear
                {74,NoThrow,0,1,{Void},{StoreClear}},
                // push_back
                {75,0,0,1,{Void,Char},{StoreTryPushBack,17}},
                // pop_back
                {76,0,0,2,{Void},{48,17,44,73}},
                // swap
                {77,NoThrow,0,1,{Void,Write},{MoveStore,StoreMoveConstruct,MoveStore,StoreMoveAssign,MoveStore,StoreMoveAssign}},
                // assign
                {78,0,0,2,{Write,Chars,Size},{StoreTryAssign,17}},
                {79,0,0,1,{Write,Chars},{18,78}},
                {80,0,0,1,{Write,Read},{35}},
                {81,0,0,1,{Write,View},{ViewData,ViewSize,78}},
                {82,0,4,2,{Write,Read,Size,Size},{19,42,78}},
                {83,0,0,3,{Write,Input,Input},{}},
                {84,0,0,4,{Write,Size,Char},{StoreCreate,StoreTryResize,17,MoveStore,StoreMoveAssign}},
                // append
                {85,0,0,2,{Write,Chars,Size},{StoreTryAppend,17}},
                {86,0,0,1,{Write,View},{ViewData,ViewSize,85}},
                {87,0,0,2,{Write,Input,Input},{}},
                {88,0,0,1,{Write,Chars},{18,85}},
                {89,0,0,1,{Write,Read},{42,44,85}},
                {90,0,4,2,{Write,Read,Size,Size},{19,42,85}},
                {91,0,0,3,{Write,Size,Char},{47,44,17,44,73}},
                // operator+=
                {92,0,0,1,{Write,Read},{89}},
                {93,0,0,1,{Write,Chars},{88}},
                {94,0,0,1,{Write,View},{CopyView,86}},
                {95,0,0,2,{Write,Char},{75}},
                // replace
                {96,0,0,1,{Write,Size,Size,Chars,Size},{27,98}},
                {97,0,0,2,{Write,Size,Size,SourceRef},{}},
                {98,0,0,4,{Write,Size,Size,Read},{19,44,47,44,17,StoreTryReplaceFrom,ThrowFailure}},
                // erase
                {99,0,3,1,{Write,Size,Size},{23,98}},
                {100,0,0,5,{Data,Chars,Chars},{62,44,44,17,99,58}},
                {101,0,0,1,{Data,Chars},{100}},
                // insert
                {102,0,0,3,{Data,Chars,Char},{62,104,58}},
                {103,0,0,1,{Write,Size,Read},{98}},
                {104,0,0,4,{Write,Size,Chars,Size},{44,47,44,17,23,StoreTryAssign,ThrowFailure,103}},
                {105,0,0,1,{Write,Size,Chars},{18,104}},
                {106,0,0,2,{Write,Size,Size,Char},{44,47,44,17,31,103}},
                // substr
                {107,ReadOnly,3,2,{Owner,Size,Size},{19,42,27}},
                // compare
                {108,ReadOnly,0,1,{Int,Read},{42,44,42,44,21}},
                {109,NoThrow|ReadOnly,0,1,{Int,View},{42,44,ViewRange,CopyView,ViewCompare40}},
                {110,ReadOnly,0,1,{Int,Size,Size,View},{42,44,ViewRange,CopyView,ViewCompare41}},
                {111,ReadOnly,0,1,{Int,Chars},{42,44,18,21}},
                {112,ReadOnly,0,3,{Int,Size,Size,Chars,Size},{19,17,42,21}},
                {113,ReadOnly,0,1,{Int,Size,Size,Chars},{18,112}},
                {114,ReadOnly,0,1,{Int,Size,Size,Read},{42,44,112}},
                // find
                {115,ReadOnly,0,5,{Size,Chars,Size,Size},{17,44,44,44,42,TraitsCompare}},
                {116,ReadOnly,2,1,{Size,Chars,Size},{18,115}},
                {117,ReadOnly,2,1,{Size,Read,Size},{42,44,115}},
                {118,NoThrow|ReadOnly,2,1,{Size,View,Size},{42,44,ViewRange,CopyView,ViewFind}},
                {119,ReadOnly,2,3,{Size,Char,Size},{44,42,44,TraitsFind,42}},
                // rfind
                {120,ReadOnly,0,7,{Size,Chars,Size,Size},{17,44,44,42,TraitsCompare}},
                {121,ReadOnly,2,1,{Size,Chars,Size},{18,120}},
                {122,ReadOnly,2,1,{Size,Read,Size},{42,44,120}},
                {123,NoThrow|ReadOnly,2,1,{Size,View,Size},{42,44,ViewRange,CopyView,ViewRfind}},
                {124,ReadOnly,2,1,{Size,Char,Size},{120}},
                // find_first_of
                {125,NoThrow|ReadOnly,2,1,{Size,View,Size},{42,44,ViewRange,CopyView,ViewFindFirstOf}},
                {126,ReadOnly,0,3,{Size,Chars,Size,Size},{17,44,42,TraitsFind}},
                {127,ReadOnly,2,1,{Size,Chars,Size},{18,126}},
                {128,ReadOnly,2,1,{Size,Read,Size},{42,44,126}},
                {129,NoThrow|ReadOnly,2,1,{Size,Char,Size},{119}},
                // find_first_not_of
                {130,NoThrow|ReadOnly,2,2,{Size,Char,Size},{44,42,TraitsEq}},
                {131,NoThrow|ReadOnly,2,1,{Size,View,Size},{42,44,ViewRange,CopyView,ViewFindFirstNotOf}},
                {132,ReadOnly,0,3,{Size,Chars,Size,Size},{17,44,42,TraitsFind}},
                {133,ReadOnly,2,1,{Size,Chars,Size},{18,132}},
                {134,ReadOnly,2,1,{Size,Read,Size},{42,44,132}},
                // find_last_of
                {135,NoThrow|ReadOnly,2,1,{Size,View,Size},{42,44,ViewRange,CopyView,ViewFindLastOf}},
                {136,ReadOnly,0,1,{Size,Chars,Size,Size},{20}},
                {137,ReadOnly,2,1,{Size,Chars,Size},{18,136}},
                {138,NoThrow|ReadOnly,2,1,{Size,Read,Size},{42,44,20}},
                {139,NoThrow|ReadOnly,2,1,{Size,Char,Size},{20}},
                // find_last_not_of
                {140,NoThrow|ReadOnly,2,1,{Size,View,Size},{42,44,ViewRange,CopyView,ViewFindLastNotOf}},
                {141,ReadOnly,0,1,{Size,Chars,Size,Size},{20}},
                {142,ReadOnly,2,1,{Size,Chars,Size},{18,141}},
                {143,NoThrow|ReadOnly,2,1,{Size,Read,Size},{42,44,20}},
                {144,NoThrow|ReadOnly,2,1,{Size,Char,Size},{20}},
            };
            static_assert(sizeof(plan)/sizeof(plan[0])==127);
            return plan;
        }
    };
