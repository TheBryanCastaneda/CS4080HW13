#include <stddef.h>
#include <stdio.h>

#include "../c/object.h"

int main(void) {
  printf("GC_COMPACT_HEADER=%d\n", GC_COMPACT_HEADER);
  printf("Pointer size: %zu\n", sizeof(Obj*));
  printf("ObjType enum size: %zu\n", sizeof(ObjType));
  printf("Obj header size: %zu\n", sizeof(Obj));

  printf(
      "Field sizes: type=%zu, mark=%zu, next=%zu\n",
      sizeof(((Obj*)0)->type),
      sizeof(((Obj*)0)->isMarked),
      sizeof(((Obj*)0)->next));

  printf(
      "Field offsets: type=%zu, mark=%zu, next=%zu\n",
      offsetof(Obj, type),
      offsetof(Obj, isMarked),
      offsetof(Obj, next));

  printf("ObjFunction: %zu\n", sizeof(ObjFunction));
  printf("ObjClosure: %zu\n", sizeof(ObjClosure));
  printf("ObjUpvalue: %zu\n", sizeof(ObjUpvalue));
  printf("ObjNative: %zu\n", sizeof(ObjNative));
  printf("ObjString: %zu\n", sizeof(ObjString));

  return 0;
}
