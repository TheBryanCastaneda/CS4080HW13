#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#include "compiler.h"
#include "gc_rc.h"
#include "memory.h"
#include "object.h"
#include "table.h"
#include "vm.h"

#define GC_MIN_HEAP ((size_t)1024 * 1024)

void pushGCRoot(GCRoot* root, Value value) {
  root->value = value;
  root->previous = vm.roots;
  vm.roots = root;
}

void popGCRoot(GCRoot* root) {
  assert(vm.roots == root);
  vm.roots = root->previous;
}

void* reallocate(void* pointer, size_t oldSize, size_t newSize) {
  assert(vm.bytesAllocated >= oldSize);
  vm.bytesAllocated -= oldSize;
  vm.bytesAllocated += newSize;

  if (newSize > oldSize && vm.gcEnabled && !vm.gcRunning) {
#ifdef DEBUG_STRESS_GC
    collectGarbage();
#else
    if (vm.bytesAllocated > vm.nextGC) {
      collectGarbage();
    }
#endif
  }

  if (newSize == 0) {
    free(pointer);
    return NULL;
  }

  void* result = realloc(pointer, newSize);
  if (result == NULL) exit(1);
  return result;
}

void visitValue(Value value, GCVisitor visitor) {
  if (IS_OBJ(value)) {
    visitor(AS_OBJ(value));
  }
}

void visitRoots(GCVisitor visitor) {
  int stackCount = vm.stack == NULL
      ? 0
      : (int)(vm.stackTop - vm.stack);

  for (int i = 0; i < stackCount; i++) {
    visitValue(vm.stack[i], visitor);
  }

  for (int i = 0; i < vm.frameCount; i++) {
    visitor((Obj*)vm.frames[i].function);
    visitor((Obj*)vm.frames[i].closure);
  }

  for (ObjUpvalue* upvalue = vm.openUpvalues;
       upvalue != NULL;
       upvalue = upvalue->next) {
    visitor((Obj*)upvalue);
  }

  for (GCRoot* root = vm.roots;
       root != NULL;
       root = root->previous) {
    visitValue(root->value, visitor);
  }

  visitTable(&vm.globals, visitor);
  visitTable(&vm.globalConstants, visitor);
  visitCompilerRoots(visitor);
}

void visitObjectReferences(Obj* object, GCVisitor visitor) {
  switch (object->type) {
    case OBJ_FUNCTION: {
      ObjFunction* function = (ObjFunction*)object;
      visitor((Obj*)function->name);

      for (int i = 0; i < function->chunk.constants.count; i++) {
        visitValue(function->chunk.constants.values[i], visitor);
      }

      break;
    }

    case OBJ_CLOSURE: {
      ObjClosure* closure = (ObjClosure*)object;
      visitor((Obj*)closure->function);

      for (int i = 0; i < closure->upvalueCount; i++) {
        visitor((Obj*)closure->upvalues[i]);
      }

      break;
    }

    case OBJ_UPVALUE:
      visitValue(((ObjUpvalue*)object)->closed, visitor);
      break;

    case OBJ_NATIVE:
    case OBJ_STRING:
      break;
  }
}

static bool objectIsMarked(const Obj* object) {
#if GC_EPOCH_MARK
  return object->isMarked == vm.markEpoch;
#else
  return object->isMarked;
#endif
}

void markObject(Obj* object) {
  if (object == NULL || objectIsMarked(object)) {
    return;
  }

#if GC_EPOCH_MARK
  object->isMarked = vm.markEpoch;
#else
  object->isMarked = true;
#endif

  if (vm.grayCapacity < vm.grayCount + 1) {
    if (vm.grayCapacity > INT_MAX / 2) {
      exit(1);
    }

    int capacity = GROW_CAPACITY(vm.grayCapacity);

    if ((size_t)capacity > SIZE_MAX / sizeof(Obj*)) {
      exit(1);
    }

    Obj** grayStack = (Obj**)realloc(
        vm.grayStack, sizeof(Obj*) * (size_t)capacity);

    if (grayStack == NULL) {
      exit(1);
    }

    vm.grayStack = grayStack;
    vm.grayCapacity = capacity;
  }

  vm.grayStack[vm.grayCount++] = object;
}

void markValue(Value value) {
  visitValue(value, markObject);
}

static void traceReferences(void) {
  while (vm.grayCount > 0) {
    Obj* object = vm.grayStack[--vm.grayCount];
    visitObjectReferences(object, markObject);
  }
}

static void sweep(void) {
  Obj* previous = NULL;
  Obj* object = vm.objects;

  while (object != NULL) {
    if (objectIsMarked(object)) {
#if !GC_EPOCH_MARK
      object->isMarked = false;
#endif
      previous = object;
      object = object->next;
    } else {
      Obj* unreached = object;
      object = object->next;

      if (previous == NULL) {
        vm.objects = object;
      } else {
        previous->next = object;
      }

      freeObject(unreached);
    }
  }
}

void collectGarbage(void) {
  if (vm.gcRunning) {
    return;
  }

  vm.gcRunning = true;
  size_t before = vm.bytesAllocated;

#if GC_HYBRID_RC
  collectReferenceCounts();
#endif

#if GC_EPOCH_MARK
  vm.markEpoch = !vm.markEpoch;
#endif

  visitRoots(markObject);
  traceReferences();
  sweep();

  assert(before >= vm.bytesAllocated);
  size_t collected = before - vm.bytesAllocated;
  vm.collectionCount++;
  vm.collectedBytes += collected;

  if (vm.bytesAllocated > SIZE_MAX / 2) {
    vm.nextGC = SIZE_MAX;
  } else {
    vm.nextGC = vm.bytesAllocated * 2;
  }

  if (vm.nextGC < GC_MIN_HEAP) {
    vm.nextGC = GC_MIN_HEAP;
  }

#ifdef DEBUG_LOG_GC
  fprintf(
      stderr,
      "GC %zu: collected %zu bytes; %zu remain; next at %zu\n",
      vm.collectionCount, collected, vm.bytesAllocated, vm.nextGC);
#endif

  vm.gcRunning = false;
}
