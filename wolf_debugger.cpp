#include <stdio.h>

#include "wolf_debugger.h"
#include "wolf_value.h"

static int simpleInstruction(const char* name, int offset) {
	printf("%s\n", name);
	return offset + 1;
}

static int constantInstruction(const char* name, Chunk* chunk, int offset) {
	uint8_t address = chunk->code.items[offset + 1];
	printf("%-16s %4d '", name, address);
	printValue(chunk->constants.items[address]);
	printf("'\n");
	return offset + 2;
}

static int longConstantInstruction(const char* name, Chunk* chunk, int offset) {
	uint32_t address = chunk->code.items[offset + 1] << 16;
	address |= chunk->code.items[offset + 2] << 8;
	address |= chunk->code.items[offset + 3];
	printf("%-16s %4d '", name, address);
	printValue(chunk->constants.items[address]);
	printf("'\n");
	return offset + 4;
}

void disassembleChunk(Chunk* chunk, const char* name) {
	printf("== %s ==\n", name);

	for (int offset = 0; offset < chunk->code.count;) {
		offset = disassembleInstruction(chunk, offset);
	}
}

int disassembleInstruction(Chunk* chunk, int offset) {
	printf("%04d ", offset);
	if (offset > 0 && (chunk->getLine(offset) == chunk->getLine(offset - 1))) {
		printf("   | ");
	}
	else {
		printf("%4d ", chunk->getLine((unsigned int)offset));
	}

	uint8_t instruction = chunk->code.items[offset];
	switch (instruction) {
		case OP_CONSTANT:
			return constantInstruction("OP_CONSTANT", chunk, offset);
		case OP_CONSTANT_LONG:
			return longConstantInstruction("OP_CONSTANT_LONG", chunk, offset);
		case OP_RETURN:
			return simpleInstruction("OP_RETURN", offset);
		default:
			printf("Unknown opcode %d\n", instruction);
			return offset + 1;
	}
}