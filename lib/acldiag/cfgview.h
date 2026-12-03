#ifndef	acldiag_cfgview_h
#define acldiag_cfgview_h

#include <acldef.h>
#include <aclspv/diag.h>

/** 
 * returns the offset into the arena.
 * on failure the arena and its used size are left untouched, and
 * 0xffffffff is returned.
 * */
aclspv_diag_stroff_t acldiag_cfgview(
		const aclspv_diag_strview_t c,
		x_aclspv_vec* ae2f_restrict rdwr,
		aclspv_diag_stroff_t* ae2f_restrict rdwr_sz
		);

#endif
