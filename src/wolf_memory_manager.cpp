#include <stdlib.h>
#include <stdio.h>

#include "wolf_vm.h"
#include "wolf_memory_manager.h"

bool gcPaused = false;
Object* firstObject;
Object* lastObject;
vector<uint64_t> objectStackAddresses;
vector<Object*> greyObjects = {};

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

void addObjectStackAddress(uint64_t address) {
	objectStackAddresses.push_back(address);
}

bool hasObjectStackAddress(int64_t offsetFromTop) {
	return offsetFromTop < objectStackAddresses.size();
}

uint64_t getObjectStackAddress(int64_t offsetFromTop) {
	return objectStackAddresses[objectStackAddresses.size() - 1 - offsetFromTop];
}

void setObjectStackAddress(int64_t offsetFromTop, uint64_t address) {
	objectStackAddresses[objectStackAddresses.size() - 1 - offsetFromTop] = address;
}

void popObjectStackAddress() {
	objectStackAddresses.pop_back();
}

void registerObject(Object* object) {
	#ifdef DEBUG_LOG_GC
		printf("Registering object ");
		printObject(Value(object));
		printf("\n");
		printf("Type: %s\n", object->type->name);
	#endif

	if(lastObject != nullptr) {
		lastObject->next = object;
	}
	else {
		firstObject = object;
	}
	lastObject = object;

	#ifdef DEBUG_LOG_GC
		printf("Done registering object ");
		printObject(Value(lastObject));
		printf("\n");
	#endif
}

void freeObject(Object* object) {
	if(object == nullptr) {
		return;
	}

	#ifdef DEBUG_LOG_GC
		printf("Deleting object ");
		printObject(Value(object));
		printf("\n");
	#endif

	switch(getTypeTag(object->type)) {
		case TAG_STRING: {
			delete (String*) object;
			break;
		}
		case TAG_ANY:
		case TAG_NUMBER: {
			delete (TaggedValue*) object;
			break;
		}
		case TAG_CALLABLE: {
			Callable* callable = (Callable*) object;
			if(callable->callableType != WOLF_CALLABLE) {
				delete (WolfCallable*) object;
			}
			else {
				delete (NativeCallable*) object;
			}
			break;
		}
		case TAG_CLASS_DEF: {
			delete (ClassTypeDef*) object;
		}
		case TAG_USER_DEFINED_CLASS: {
			delete (ClassInstance*) object;
		}
	}
}

void markObject(Object* object) {
	if(object == nullptr || object->marked) {
		return;
	}

	#ifdef DEBUG_LOG_GC
		printf("Marked object ");
		printObject(Value(object));
		printf("\n");
	#endif

	object->marked = true;

	greyObjects.push_back(object);
}

void markChunk(Chunk* chunk) {
	if(chunk == nullptr) {
		return;
	}

	for(int i = 0; i < chunk->objectConstantAddresses.size(); i++) {
		markObject(chunk->constants[chunk->objectConstantAddresses[i]].object);
	}
}

void markRoots() {
	for(int i = 0; i < objectStackAddresses.size(); i++) {
		markObject(getVM().stack[objectStackAddresses[i]].object);
	}

	for(int i = 0; i < getVM().callStack.size(); i++) {
		markObject(getVM().callStack[i]);
	}

	markChunk(getVM().chunk);

	for(int i = 0; i < nativeCallables.size(); i++) {
		markObject(&nativeCallables[i]);
	}

	for(int i = 0; i < compilerObjects.size(); i++) {
		markObject(compilerObjects[i]);
	}

	for(int i = 0; i < userDefinedClassTypes.size(); i++) {
		markObject(userDefinedClassTypes[i]->classDef);
	}
}

void markObectReferences(Object* object) {
	#ifdef DEBUG_LOG_GC
		printf("Tracing references of object ");
		printObject(Value(object));
		printf("\n");
	#endif

	switch(getTypeTag(object->type)) {
		case TAG_NUMBER:
		case TAG_STRING: {
			break;
		}
		case TAG_ANY: {
			TaggedValue* taggedValue = (TaggedValue*) object;
			if(!taggedValue->tagType->inPlace) {
				markObject(taggedValue->value.object);
			}
			break;
		}
		case TAG_CALLABLE: {
			#ifdef DEBUG_LOG_GC
				printf("Object ");
				printObject(Value(object));
				printf(" is a callable.\n");
			#endif
			Callable* callable = (Callable*) object;
			markObject(callable->name);
			if(callable->callableType == WOLF_CALLABLE) {
				WolfCallable* wolfCallable = (WolfCallable*) callable;
				markChunk(wolfCallable->chunk);
				for(int i = 0; i < wolfCallable->frozenObjectAddresses.size(); i++) {
					uint64_t address = wolfCallable->frozenObjectAddresses[i];
					markObject(Value(wolfCallable->frozenVars[address]).object);
				}
				if(wolfCallable->frozenClassInstance != nullptr) {
					markObject(wolfCallable->frozenClassInstance);
				}
			}
			break;
		}
		case TAG_CLASS_DEF: {
			ClassTypeDef* classDef = (ClassTypeDef*) object;
			markObject(classDef->name);
			printf(classDef->name->marked ? "Class name is marked\n" : "Class name isn't marked\n");
			for(int i = 0; i < classDef->varNames.size(); i++) {
				markObject(classDef->varNames[i]);
			}
			printf("There are %d functions\n", classDef->functionDefinitions.size());
			for(int i = 0; i < classDef->functionDefinitions.size(); i++) {
				markObject(classDef->functionDefinitions[i]);
			}
			markObject(classDef->initializer);
			break;
		}
		case TAG_USER_DEFINED_CLASS: {
			ClassInstance* classInstance = (ClassInstance*) object;
			for(int i = 0; i < classInstance->classDef->varTypes.size(); i++) {
				Type* varType = classInstance->classDef->varTypes[i];
				if(!varType->inPlace) {
					markObject(classInstance->varValues[i].object);
				}
			}
			break;
		}
	}
}

void traceReferences() {
	while(!greyObjects.empty()) {
		Object* object = greyObjects.back();
		markObectReferences(object);
		greyObjects.pop_back();
	}
}

void handleWeakReferences() {
	StringDeduplicator& stringDeduplicator = getVM().stringDeduplicator;

	for(int i = 0; i < stringDeduplicator.strings.capacity; i++) {
		Object* string = stringDeduplicator.strings.entries[i].key.object;
		if(string == nullptr) {
			continue;
		}

		if(!string->marked) {
			stringDeduplicator.strings.entries[i].key = nullptr;
			stringDeduplicator.strings.entries[i].value = stringDeduplicator.strings.tombstoneValue;
		}
	}
}

void deleteUnmarked() {
	Object* object = firstObject;
	Object* previous = nullptr;

	while(object != nullptr) {
		if(object->marked) {
			object->marked = false;
			previous = object;
			object = object->next;
		}
		else {
			Object* unreached = object;
			object = object->next;

			freeObject(unreached);
			if(previous == nullptr) {
				firstObject = object;
			}
			else {
				previous->next = object;
			}
		}
	}

	lastObject = previous;
}

void collectGarbage() {
	if(gcPaused) {
		#ifdef DEBUG_LOG_GC
			printf("Garbage collection skipped\n");
		#endif
		return;
	}

	#ifdef DEBUG_LOG_GC
		printf("Starting garbage collection\n");
	#endif

	markRoots();
	traceReferences();
	handleWeakReferences();
	deleteUnmarked();

	#ifdef DEBUG_LOG_GC
		printf("Done with garbage collection\n");
	#endif
}

void pauseGC() {
	gcPaused = true;
}

void unpauseGC() {
	gcPaused = false;
	collectGarbage();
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