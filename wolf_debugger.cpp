#include <stdio.h>

#include "wolf_debugger.h"
#include "wolf_value.h"

static int simpleInstruction(const char* name, int offset) {
	printf("%s\n", name);
	return offset + 1;
}

static int singleTagInstruction(const char* name, Chunk* chunk, int offset) {
	uint8_t typeTag = chunk->code[offset + 1];
	printf("%-16s %4d '%s'\n", name, typeTag, getTagType(typeTag).name);
	return offset + 2;
}

static int constantInstruction(const char* name, Chunk* chunk, int offset) {
	uint8_t address = chunk->code[offset + 1];
	printf("%-16s %4d '", name, address);
	printInt(chunk->constants[address]);
	printf("'\n");
	return offset + 2;
}

static int longConstantInstruction(const char* name, Chunk* chunk, int offset) {
	uint32_t address = chunk->code[offset + 1] << 16;
	address |= chunk->code[offset + 2] << 8;
	address |= chunk->code[offset + 3];
	printf("%-16s %4d '", name, address);
	printInt(chunk->constants[address]);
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
		case OP_TERNARY:
			return simpleInstruction("OP_TERNARY", offset);
		case OP_NOT_INT:
			return simpleInstruction("OP_NOT_INT", offset);
		case OP_BIT_NOT_TAGGED:
			return simpleInstruction("OP_BIT_NOT_TAGGED", offset);
		case OP_NEGATE_INT:
			return simpleInstruction("OP_NEGATE_INT", offset);
		case OP_NEGATE_FLOAT:
			return simpleInstruction("OP_NEGATE_FLOAT", offset);
		case OP_NEGATE_TAGGED:
			return simpleInstruction("OP_NEGATE_TAGGED", offset);
		case OP_ADD_INT:
			return simpleInstruction("OP_ADD_INT", offset);
		case OP_ADD_FLOAT:
			return simpleInstruction("OP_ADD_FLOAT", offset);
		case OP_ADD_TAGGED:
			return simpleInstruction("OP_ADD_TAGGED", offset);
		case OP_MULTIPLY_INT:
			return simpleInstruction("OP_MULTIPLY_INT", offset);
		case OP_MULTIPLY_FLOAT:
			return simpleInstruction("OP_MULTIPLY_FLOAT", offset);
		case OP_MULTIPLY_TAGGED:
			return simpleInstruction("OP_MULTIPLY_TAGGED", offset);
		case OP_DIVIDE_INT:
			return simpleInstruction("OP_DIVIDE_INT", offset);
		case OP_DIVIDE_FLOAT:
			return simpleInstruction("OP_DIVIDE_FLOAT", offset);
		case OP_DIVIDE_TAGGED:
			return simpleInstruction("OP_DIVIDE_TAGGED", offset);
		case OP_EXPONENTIATE_INT:
			return simpleInstruction("OP_EXPONENTIATE_INT", offset);
		case OP_EXPONENTIATE_FLOAT:
			return simpleInstruction("OP_EXPONENTIATE_FLOAT", offset);
		case OP_EXPONENTIATE_TAGGED:
			return simpleInstruction("OP_EXPONENTIATE_TAGGED", offset);
		case OP_AND_INT:
			return simpleInstruction("OP_AND_INT", offset);
		case OP_AND_TAGGED:
			return simpleInstruction("OP_AND_TAGGED", offset);
		case OP_OR_INT:
			return simpleInstruction("OP_OR_INT", offset);
		case OP_OR_TAGGED:
			return simpleInstruction("OP_OR_TAGGED", offset);
		case OP_XOR_INT:
			return simpleInstruction("OP_XOR_INT", offset);
		case OP_XOR_TAGGED:
			return simpleInstruction("OP_XOR_TAGGED", offset);
		case OP_LEFT_SHIFT_INT:
			return simpleInstruction("OP_LEFT_SHIFT_INT", offset);
		case OP_LEFT_SHIFT_TAGGED:
			return simpleInstruction("OP_LEFT_SHIFT_TAGGED", offset);
		case OP_RIGHT_SHIFT_INT:
			return simpleInstruction("OP_RIGHT_SHIFT_INT", offset);
		case OP_RIGHT_SHIFT_TAGGED:
			return simpleInstruction("OP_RIGHT_SHIFT_TAGGED", offset);
		case OP_PRINT_BOOL:
			return simpleInstruction("OP_PRINT_BOOL", offset);
		case OP_PRINT_CHAR:
			return simpleInstruction("OP_PRINT_CHAR", offset);
		case OP_PRINT_INT:
			return simpleInstruction("OP_PRINT_INT", offset);
		case OP_PRINT_FLOAT:
			return simpleInstruction("OP_PRINT_FLOAT", offset);
		case OP_PRINT_TAGGED:
			return simpleInstruction("OP_PRINT_TAGGED", offset);
		case OP_CHAR_TO_INT:
			return simpleInstruction("OP_CHAR_TO_INT", offset);
		case OP_INT_TO_FLOAT:
			return simpleInstruction("OP_INT_TO_FLOAT", offset);
		case OP_FLOAT_TO_INT:
			return simpleInstruction("OP_FLOAT_TO_INT", offset);
		case OP_INT_TO_CHAR:
			return simpleInstruction("OP_INT_TO_CHAR", offset);
		case OP_CHAR_TO_BOOL:
			return simpleInstruction("OP_CHAR_TO_BOOL", offset);
		case OP_INT_TO_BOOL:
			return simpleInstruction("OP_INT_TO_BOOL", offset);
		case OP_FLOAT_TO_BOOL:
			return simpleInstruction("OP_FLOAT_TO_BOOL", offset);
		case OP_BOOL_TO_CHAR:
			return simpleInstruction("OP_BOOL_TO_CHAR", offset);
		case OP_BOOL_TO_BOOL64:
			return simpleInstruction("OP_BOOL_TO_BOOL64", offset);
		case OP_DETAG_AS:
			return singleTagInstruction("OP_DETAG_AS", chunk, offset);
		case OP_TAG:
			return singleTagInstruction("OP_TAG", chunk, offset);
		case OP_RETURN:
			return simpleInstruction("OP_RETURN", offset);
		default:
			printf("Unknown opcode %d\n", instruction);
			return offset + 1;
	}
}