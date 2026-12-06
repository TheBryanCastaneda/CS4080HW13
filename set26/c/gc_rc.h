#ifndef clox_gc_rc_h
#define clox_gc_rc_h

#include "common.h"

#ifndef GC_HYBRID_RC
#define GC_HYBRID_RC 0
#endif

void collectReferenceCounts(void);
size_t rcLastFreedObjects(void);
size_t rcLastScratchBytes(void);

#endif
