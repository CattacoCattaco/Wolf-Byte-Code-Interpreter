#include <stdio.h>

#include "wolf_debugger.h"
#include "wolf_value.h"

static int simpleInstruction(const char* name, int offset) {
	printf("%s\n", name);
	return offset + 1;
}

static int constantInstruction(const char* name, Chunk* chunk, int offset) {
	uint8_t address = chunk->code[offset + 1];
	printf("%-16s %4d '", name, address);
	printValue(chunk->constants[address]);
	printf("'\n");
	return offset + 2;
}

static int longConstantInstruction(const char* name, Chunk* chunk, int offset) {
	uint32_t address = chunk->code[offset + 1] << 16;
	address |= chunk->code[offset + 2] << 8;
	address |= chunk->code[offset + 3];
	printf("%-16s %4d '", name, address);
	printValue(chunk->constants[address]);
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
	if (false) {//(offset > 0 && (chunk->getLine(offset) == chunk->getLine(offset - 1))) {
		printf("   | ");
	}
	else {
		printf("%4d ", chunk->getLine((unsigned int)offset));
	}

	uint8_t instruction = chunk->code[offset];
	switch (instruction) {
		case OP_CONSTANT:
			return constantInstruction("OP_CONSTANT", chunk, offset);
		case OP_CONSTANT_LONG:
			return longConstantInstruction("OP_CONSTANT_LONG", chunk, offset);
		case OP_NEGATE:
			return simpleInstruction("OP_NEGATE", offset);
		case OP_BIT_NOT:
			return simpleInstruction("OP_BIT_NOT", offset);
		case OP_ADD:
			return simpleInstruction("OP_ADD", offset);
		case OP_MULTIPLY:
			return simpleInstruction("OP_MULTIPLY", offset);
		case OP_DIVIDE:
			return simpleInstruction("OP_DIVIDE", offset);
		case OP_EXPONENTIATE:
			return simpleInstruction("OP_EXPONENTIATE", offset);
		case OP_BIT_AND:
			return simpleInstruction("OP_BIT_AND", offset);
		case OP_BIT_OR:
			return simpleInstruction("OP_BIT_OR", offset);
		case OP_BIT_XOR:
			return simpleInstruction("OP_BIT_XOR", offset);
		case OP_LEFT_SHIFT:
			return simpleInstruction("OP_LEFT_SHIFT", offset);
		case OP_RIGHT_SHIFT:
			return simpleInstruction("OP_RIGHT_SHIFT", offset);
		case OP_RETURN:
			return simpleInstruction("OP_RETURN", offset);
		default:
			printf("Unknown opcode %d\n", instruction);
			return offset + 1;
	}
}