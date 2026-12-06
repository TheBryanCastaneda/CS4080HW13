#include <assert.h>
#include <stdlib.h>

#include "gc_rc.h"
#include "memory.h"
#include "object.h"
#include "vm.h"

typedef struct {
  Obj* object;
  size_t references;
} RCEntry;

static RCEntry* entries;
static size_t capacity;
static Obj** queue;
static size_t queueCount;
static size_t objectCount;
static size_t lastFreed;
static size_t lastScratch;

static RCEntry* findObject(Obj* object) {
  uintptr_t hash = (uintptr_t)object;
  hash >>= 3;
  hash ^= hash >> 7;
  hash *= (uintptr_t)2654435761u;

  size_t index = (size_t)hash & (capacity - 1);

  while (entries[index].object != NULL &&
      entries[index].object != object) {
    index = (index + 1) & (capacity - 1);
  }

  return &entries[index];
}

static void addReference(Obj* object) {
  if (object == NULL) {
    return;
  }

  RCEntry* entry = findObject(object);
  assert(entry->object == object);

  if (entry->references == SIZE_MAX) {
    exit(1);
  }

  entry->references++;
}

static void removeReference(Obj* object) {
  if (object == NULL) {
    return;
  }

  RCEntry* entry = findObject(object);
  assert(entry->object == object);
  assert(entry->references > 0);

  entry->references--;

  if (entry->references == 0) {
    assert(queueCount < objectCount);
    queue[queueCount++] = object;
  }
}

void collectReferenceCounts(void) {
  assert(vm.gcRunning);

  lastFreed = 0;
  lastScratch = 0;
  objectCount = 0;
  queueCount = 0;

  for (Obj* object = vm.objects;
       object != NULL;
       object = object->next) {
    if (objectCount == SIZE_MAX) {
      exit(1);
    }

    objectCount++;
  }

  if (objectCount == 0) {
    return;
  }

  if (objectCount > SIZE_MAX / 2) {
    exit(1);
  }

  capacity = 8;

  while (capacity < objectCount * 2) {
    if (capacity > SIZE_MAX / 2) {
      exit(1);
    }

    capacity *= 2;
  }

  if (capacity > SIZE_MAX / sizeof(RCEntry) ||
      objectCount > SIZE_MAX / sizeof(Obj*)) {
    exit(1);
  }

  size_t entryBytes = capacity * sizeof(RCEntry);
  size_t queueBytes = objectCount * sizeof(Obj*);

  if (entryBytes > SIZE_MAX - queueBytes) {
    exit(1);
  }

  lastScratch = entryBytes + queueBytes;

  entries = calloc(capacity, sizeof(RCEntry));
  queue = malloc(queueBytes);

  if (entries == NULL || queue == NULL) {
    exit(1);
  }

  for (Obj* object = vm.objects;
       object != NULL;
       object = object->next) {
    RCEntry* entry = findObject(object);
    assert(entry->object == NULL);
    entry->object = object;
  }

  for (Obj* object = vm.objects;
       object != NULL;
       object = object->next) {
    visitObjectReferences(object, addReference);
  }

  visitRoots(addReference);

  for (size_t i = 0; i < capacity; i++) {
    if (entries[i].object != NULL &&
        entries[i].references == 0) {
      assert(queueCount < objectCount);
      queue[queueCount++] = entries[i].object;
    }
  }

  for (size_t i = 0; i < queueCount; i++) {
    visitObjectReferences(queue[i], removeReference);
  }

  Obj* previous = NULL;
  Obj* object = vm.objects;

  while (object != NULL) {
    Obj* next = object->next;
    RCEntry* entry = findObject(object);

    if (entry->references == 0) {
      if (previous == NULL) {
        vm.objects = next;
      } else {
        previous->next = next;
      }
    } else {
      previous = object;
    }

    object = next;
  }

  free(entries);
  entries = NULL;
  capacity = 0;

  lastFreed = queueCount;

  for (size_t i = 0; i < queueCount; i++) {
    freeObject(queue[i]);
  }

  free(queue);
  queue = NULL;
  queueCount = 0;
  objectCount = 0;
}

size_t rcLastFreedObjects(void) {
  return lastFreed;
}

size_t rcLastScratchBytes(void) {
  return lastScratch;
}
