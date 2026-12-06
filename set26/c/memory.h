#ifndef clox_memory_h
#define clox_memory_h

#include "common.h"
#include "value.h"

#ifndef GC_EPOCH_MARK
#define GC_EPOCH_MARK 1
#endif

#define GROW_CAPACITY(capacity) \
    ((capacity) < 8 ? 8 : (capacity) * 2)

#define GROW_ARRAY(type, pointer, oldCount, newCount) \
    (type*)reallocate(pointer, sizeof(type) * (oldCount), sizeof(type) * (newCount))

#define FREE_ARRAY(type, pointer, oldCount) \
    reallocate(pointer, sizeof(type) * (oldCount), 0)

typedef struct GCRoot {
  Value value;
  struct GCRoot* previous;
} GCRoot;

typedef void (*GCVisitor)(Obj* object);

void pushGCRoot(GCRoot* root, Value value);
void popGCRoot(GCRoot* root);
void* reallocate(void* pointer, size_t oldSize, size_t newSize);
void visitValue(Value value, GCVisitor visitor);
void visitRoots(GCVisitor visitor);
void visitObjectReferences(Obj* object, GCVisitor visitor);
void markObject(Obj* object);
void markValue(Value value);
void collectGarbage(void);

#endif
