#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../c/compiler.h"
#include "../c/memory.h"
#include "../c/object.h"
#include "../c/vm.h"

#define RUNS 5
#define CALLS 200000
#define LIVE_OBJECTS 50000
#define COLLECTIONS 200

typedef struct {
  double seconds;
  size_t collections;
  size_t reclaimed;
} Sample;

static double elapsed(clock_t start, clock_t finish) {
  assert(start != (clock_t)-1);
  assert(finish != (clock_t)-1);
  return (double)(finish - start) / CLOCKS_PER_SEC;
}

static double globalNumber(const char* name) {
  ObjString* key = copyString(name, (int)strlen(name));
  Value value = NIL_VAL;
  assert(tableGet(&vm.globals, OBJ_VAL(key), &value));
  assert(IS_NUMBER(value));
  return AS_NUMBER(value);
}

static Sample allocationRun(int count) {
  initVM();

  char source[2048];
  int written = snprintf(
      source, sizeof(source),
      "fun maker26(n) {"
      "  var text = \"a\" + \"b\";"
      "  fun read() { return n + len(text); }"
      "  return read;"
      "}"
      "var keeper26 = maker26(40);"
      "var result26 = 0;"
      "for (var i = 0; i < %d; i = i + 1) {"
      "  var f = maker26(i);"
      "  result26 = result26 + f();"
      "}"
      "var kept26 = keeper26();",
      count);

  assert(written >= 0);
  assert((size_t)written < sizeof(source));

  ObjFunction* function = compile(source);
  assert(function != NULL);

  size_t beforeCollections = vm.collectionCount;
  size_t beforeReclaimed = vm.collectedBytes;

  clock_t start = clock();
  InterpretResult result = interpretFunction(function);
  clock_t finish = clock();

  assert(result == INTERPRET_OK);

  Sample sample = {
    elapsed(start, finish),
    vm.collectionCount - beforeCollections,
    vm.collectedBytes - beforeReclaimed
  };

  double expected = (double)count * (count - 1) / 2.0 +
      2.0 * count;

  assert(globalNumber("result26") == expected);
  assert(globalNumber("kept26") == 42);

  collectGarbage();

  assert(interpretSource(
      "var afterGC26 = keeper26();") == INTERPRET_OK);
  assert(globalNumber("afterGC26") == 42);

  freeVM();
  return sample;
}

static Sample survivorRun(void) {
  initVM();
  vm.nextGC = SIZE_MAX;

  GCRoot* roots = malloc(sizeof(GCRoot) * LIVE_OBJECTS);
  assert(roots != NULL);

  for (int i = 0; i < LIVE_OBJECTS; i++) {
    ObjString* string = copyString("live", 4);
    pushGCRoot(&roots[i], OBJ_VAL(string));
  }

  collectGarbage();

  size_t liveBytes = vm.bytesAllocated;
  size_t beforeCollections = vm.collectionCount;
  size_t beforeReclaimed = vm.collectedBytes;

  clock_t start = clock();

  for (int i = 0; i < COLLECTIONS; i++) {
    collectGarbage();
  }

  clock_t finish = clock();

  Sample sample = {
    elapsed(start, finish),
    vm.collectionCount - beforeCollections,
    vm.collectedBytes - beforeReclaimed
  };

  assert(sample.collections == COLLECTIONS);
  assert(sample.reclaimed == 0);
  assert(vm.bytesAllocated == liveBytes);

  for (int i = LIVE_OBJECTS - 1; i >= 0; i--) {
    assert(IS_STRING(roots[i].value));

    ObjString* string = AS_STRING(roots[i].value);
    assert(string->length == 4);
    assert(memcmp(stringChars(string), "live", 4) == 0);

    popGCRoot(&roots[i]);
  }

  free(roots);
  freeVM();
  return sample;
}

static double median(double* times) {
  for (int i = 1; i < RUNS; i++) {
    double value = times[i];
    int j = i - 1;

    while (j >= 0 && times[j] > value) {
      times[j + 1] = times[j];
      j--;
    }

    times[j + 1] = value;
  }

  return times[RUNS / 2];
}

int main(void) {
  double allocationTimes[RUNS];
  double survivorTimes[RUNS];

  printf(
      "GC_COMPACT_HEADER=%d; GC_EPOCH_MARK=%d\n",
      GC_COMPACT_HEADER, GC_EPOCH_MARK);

  allocationRun(10000);

  for (int i = 0; i < RUNS; i++) {
    Sample sample = allocationRun(CALLS);

    assert(sample.collections > 0);
    assert(sample.reclaimed > 0);

    allocationTimes[i] = sample.seconds;

    printf(
        "allocation run %d: %.6f seconds; "
        "collections: %zu; reclaimed: %zu\n",
        i + 1, sample.seconds,
        sample.collections, sample.reclaimed);
  }

  printf(
      "allocation median: %.6f seconds\n\n",
      median(allocationTimes));

  for (int i = 0; i < RUNS; i++) {
    Sample sample = survivorRun();
    survivorTimes[i] = sample.seconds;

    printf(
        "survivor run %d: %.6f seconds; collections: %zu\n",
        i + 1, sample.seconds, sample.collections);
  }

  printf(
      "survivor median: %.6f seconds\n",
      median(survivorTimes));

  return 0;
}
