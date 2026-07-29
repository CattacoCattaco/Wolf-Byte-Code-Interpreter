#include <stdlib.h>
#include <stdio.h>

#include "wolf_memory_manager.h"

void* reallocate(void* pointer, size_t oldSize, size_t newSize) {
	if (newSize > oldSize) {
		#ifdef DEBUG_STRESS_GC
			collectGarbage();
		#endif
	}
	
	if (newSize == 0) {
		delete[] ((uint8_t*)pointer);
		return nullptr;
	}

	uint8_t* result = new uint8_t[newSize];
	for(int i = 0; i < oldSize && i < newSize; i++) {
		result[i] = ((uint8_t*)pointer)[i];
	}
	delete[] ((uint8_t*)pointer);
	return (void*)result;
}

void collectGarbage() {
	#ifdef DEBUG_LOG_GC
		printf("Starting garbage collection\n");
	#endif

	#ifdef DEBUG_LOG_GC
		printf("Done with garbage collection\n");
	#endif
}

void checkHeap() {
	printf("checked heap\n");
	int heapstatus = _heapchk();
	switch(heapstatus) {
		case _HEAPOK:
			printf(" OK - heap is fine\n" );
			break;
		case _HEAPEMPTY:
			printf(" OK - heap is empty\n" );
			break;
		case _HEAPBADBEGIN:
			printf( "ERROR - bad start of heap\n" );
			break;
		case _HEAPBADNODE:
			printf( "ERROR - bad node in heap\n" );
			break;
		case _HEAPBADPTR:
			printf( "ERROR - bad pointer in heap\n" );
			break;
	}
}