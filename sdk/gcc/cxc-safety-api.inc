/* SPDX-License-Identifier: GPL-3.0-or-later
   Interfaces between CXC's parser, overload resolution and pre-genericization
   verifier.  The default C++ mode never enters the verifier.  */
#ifndef GCC_CP_CXC_SAFETY_API
#define GCC_CP_CXC_SAFETY_API
enum cxc_operation
{
  CX_RAW_NEW, CX_RAW_DELETE, CX_STAR, CX_ARROW, CX_REINTERPRET, CX_CONST_CAST,
  CX_ASM, CX_INDEX, CX_POINTER_ARITHMETIC, CX_C_CAST, CX_RETURN_LOCAL, CX_STATIC_CAST
};
extern void cxc_safety_init ();
extern void cxc_safety_finish ();
extern unsigned cxc_open_block (tree *, location_t, location_t);
extern void cxc_close_block (unsigned, location_t);
extern void cxc_check_operation (location_t, cxc_operation, tree, tree = NULL_TREE);
extern void cxc_check_binary (location_t, tree_code, tree, tree);
extern void cxc_verify_body (tree);
extern void cxc_verify_call (location_t, tree, int, tree *);
#endif
