#include "./cfgview.h"
#include <aclmem.h>
#include <string.h>

aclspv_diag_stroff_t acldiag_cfgview(
		const aclspv_diag_strview_t c,
		x_aclspv_vec* ae2f_restrict rdwr,
		aclspv_diag_stroff_t* ae2f_restrict rdwr_sz
		) {
	/** a fatal flag means an earlier allocation failed: do not touch the
	 * arena any more. */
	ae2f_ifnezerr_strict(rdwr->m_ctx && aclspv_compile_is_abort(rdwr->m_ctx->m_err))
		return (aclspv_diag_stroff_t)0xFFFFFFFFu;

	/** nothing to intern: the empty string is length 0 wherever it sits. */
	if(!c.m_sz)		return *rdwr_sz;

	/** read the arena from the end: recently added strings repeat. */
	if(c.m_sz <= *rdwr_sz) {
		aclspv_wrd_t i;
		for(i = *rdwr_sz - c.m_sz + 1; i-- > 0; ) {
			if(!memcmp(
						(const char*)rdwr->m_p + i,
						c.m_p,
						(size_t)c.m_sz)) {
				/** found. no allocation is needed. */
				return i;
			}
		}
	}

	/** not found: append it at the current end. */

	ae2f_ifnezerr_strict(c.m_sz > (aclspv_wrd_t)0xFFFFFFFFu - *rdwr_sz)
		return (aclspv_diag_stroff_t)0xFFFFFFFFu;

	ae2f_ifnezerr_strict(aclmem_cgrow(rdwr, *rdwr_sz + c.m_sz))
		return (aclspv_diag_stroff_t)0xFFFFFFFFu;

	aclmemcpy(
			(char*)rdwr->m_p + *rdwr_sz,
			c.m_p,
			c.m_sz);

	return (*rdwr_sz += c.m_sz) - c.m_sz;
}
