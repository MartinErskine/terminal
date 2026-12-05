// Linux port shim: SAL annotations become no-ops.
#pragma once
#ifndef _SAL_NOOP_
#define _SAL_NOOP_

#define _In_
#define _Out_
#define _Inout_
#define _In_z_
#define _Out_z_
#define _In_opt_
#define _Out_opt_
#define _Inout_opt_
#define _In_reads_(s)
#define _In_reads_z_(s)
#define _In_reads_bytes_(s)
#define _Out_writes_(s)
#define _Out_writes_z_(s)
#define _Out_writes_bytes_(s)
#define _Out_writes_bytes_to_opt_(s, c)
#define _Outptr_
#define _Outptr_result_z_
#define _Outptr_result_maybenull_
#define _Outptr_result_buffer_(s)
#define _Field_size_(s)
#define _Field_size_bytes_(s)
#define _Field_range_(a, b)
#define _Deref_out_
#define _Deref_in_
#define _Printf_format_string_
#define _Ret_maybenull_
#define _Post_invalid_
#define _Post_ptr_invalid_
#define _Check_return_
#define _Must_inspect_result_
#define _Success_(expr)
#define _Reserved_
#define _Const_
#define _Nullable_
#define _Null_
#define _When_(c, a)
#define _At_(t, a)
#define _Analysis_mode_(m)
#define _Use_decl_annotations_
#define _Pre_satisfies_(c)
#define _Post_satisfies_(c)
#define _Satisfies_(c)
#define _Acquires_lock_(l)
#define _Releases_lock_(l)
#define _Guarded_by_(l)
#define _Format_
#define _Frees_ptr_opt_
#define _Frees_ptr_
#define _Literal_
#define _Notnull_
#define _Maybenull_
#define _Writable_bytes_(s)
#define _Readable_bytes_(s)
#define _Null_terminated_

#ifndef __pragma
#define __pragma(x)
#endif
#ifndef _Pragma
// _Pragma is standard, keep compiler's version (defined above by std compilers)
#endif

#endif
