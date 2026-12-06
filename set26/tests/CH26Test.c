#include <assert.h>
#include <stdio.h>

#include "../c/gc_rc.h"
#include "../c/memory.h"
#include "../c/object.h"
#include "../c/vm.h"

#define main runCH25Tests
#include "CH25Test.c"
#undef main

static size_t objectCount26(void) {
  size_t count = 0;

  for (Obj* object = vm.objects;
       object != NULL;
       object = object->next) {
    count++;
  }

  return count;
}

static ObjUpvalue* cell26(void) {
  ObjUpvalue* cell = newUpvalue(0);
  cell->slot = -1;
  return cell;
}

static void graphTests26(void) {
  initVM();
  collectGarbage();

  size_t baselineBytes = vm.bytesAllocated;
  size_t baselineObjects = objectCount26();

  GCRoot rootA;
  GCRoot rootB;

  ObjUpvalue* a = cell26();
  pushGCRoot(&rootA, OBJ_VAL(a));

  ObjUpvalue* b = cell26();
  a->closed = OBJ_VAL(b);

  ObjUpvalue* c = cell26();
  b->closed = OBJ_VAL(c);

  collectGarbage();
  assert(objectCount26() == baselineObjects + 3);

  popGCRoot(&rootA);
  collectGarbage();

  assert(vm.bytesAllocated == baselineBytes);
  assert(objectCount26() == baselineObjects);

#if GC_HYBRID_RC
  assert(rcLastFreedObjects() == 3);
  assert(rcLastScratchBytes() > 0);
#endif

  a = cell26();
  pushGCRoot(&rootA, OBJ_VAL(a));

  b = cell26();
  pushGCRoot(&rootB, OBJ_VAL(b));

  c = cell26();
  a->closed = OBJ_VAL(c);
  b->closed = OBJ_VAL(c);

  collectGarbage();
  assert(objectCount26() == baselineObjects + 3);

  popGCRoot(&rootB);
  collectGarbage();

  assert(objectCount26() == baselineObjects + 2);
  assert(AS_OBJ(a->closed) == (Obj*)c);
  assert(IS_NIL(c->closed));

#if GC_HYBRID_RC
  assert(rcLastFreedObjects() == 1);
#endif

  popGCRoot(&rootA);
  collectGarbage();

  assert(vm.bytesAllocated == baselineBytes);
  assert(objectCount26() == baselineObjects);

#if GC_HYBRID_RC
  assert(rcLastFreedObjects() == 2);
#endif

  a = cell26();
  pushGCRoot(&rootA, OBJ_VAL(a));

  b = cell26();
  a->closed = OBJ_VAL(b);
  b->closed = OBJ_VAL(a);

  collectGarbage();
  assert(objectCount26() == baselineObjects + 2);

  popGCRoot(&rootA);
  collectGarbage();

  assert(vm.bytesAllocated == baselineBytes);
  assert(objectCount26() == baselineObjects);

#if GC_HYBRID_RC
  assert(rcLastFreedObjects() == 0);
#endif

  freeVM();
}

int main(void) {
  assert(runCH25Tests() == 0);
  graphTests26();

  printf(
      "CH26 graph tests passed "
      "(hybrid=%d, compact=%d, epoch=%d).\n",
      GC_HYBRID_RC, GC_COMPACT_HEADER, GC_EPOCH_MARK);

  return 0;
}
