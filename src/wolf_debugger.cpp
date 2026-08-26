#include <stdio.h>

#include "wolf_debugger.h"
#include "wolf_value.h"

static int simpleInstruction(const char* name, int offset) {
	printf("%s\n", name);
	return offset + 1;
}

static int gotoCondInstruction(const char* name, Chunk* chunk, int offset) {
	uint32_t successAdress = getBytesAsInt({
		chunk->code[offset + 1],
		chunk->code[offset + 2],
		chunk->code[offset + 3],
		chunk->code[offset + 4],
	});
	uint32_t failureAdress = getBytesAsInt({
		chunk->code[offset + 5],
		chunk->code[offset + 6],
		chunk->code[offset + 7],
		chunk->code[offset + 8],
	});

	printf("%-20s %10u %10u\n", name, successAdress, failureAdress);
	return offset + 9;
}

static int gotoNoCondInstruction(const char* name, Chunk* chunk, int offset) {
	uint32_t adress = getBytesAsInt({
		chunk->code[offset + 1],
		chunk->code[offset + 2],
		chunk->code[offset + 3],
		chunk->code[offset + 4],
	});

	printf("%-20s %10u\n", name, adress);
	return offset + 5;
}

static int endBlockInstruction(const char* name, Chunk* chunk, int offset) {
	uint8_t depth = chunk->code[offset + 1];
	printf("%-20s %4d\n", name, depth);
	return offset + 2;
}

static int returnInstruction(const char* name, Chunk* chunk, int offset) {
	uint8_t depth = chunk->code[offset + 1];
	bool hasClassInstance = chunk->code[offset + 2] != 0;
	printf("%-20s %4d %s\n", name, depth, hasClassInstance ? "has class": "no class");
	return offset + 3;
}

static int singleTagInstruction(const char* name, Chunk* chunk, int offset) {
	uint8_t typeTag = chunk->code[offset + 1];
	printf("%-20s %4d '%s'\n", name, typeTag, getTagType(typeTag)->name);
	return offset + 2;
}

static int doubleTagInstruction(const char* name, Chunk* chunk, int offset) {
	uint8_t typeTag1 = chunk->code[offset + 1];
	uint8_t typeTag2 = chunk->code[offset + 2];
	printf("%-20s %4d '%s', %4d '%s'\n", name, typeTag1, getTagType(typeTag1)->name,
			typeTag2, getTagType(typeTag2)->name);
	return offset + 3;
}

static int constantInstruction(const char* name, Chunk* chunk, int offset) {
	uint8_t address = chunk->code[offset + 1];
	printf("%-20s %4d '", name, address);
	printInt(chunk->constants[address]);
	printf("'\n");
	return offset + 2;
}

static int longConstantInstruction(const char* name, Chunk* chunk, int offset) {
	uint32_t address = chunk->code[offset + 1] << 16;
	address |= chunk->code[offset + 2] << 8;
	address |= chunk->code[offset + 3];
	printf("%-20s %4d '", name, address);
	printInt(chunk->constants[address]);
	printf("'\n");
	return offset + 4;
}

void disassembleChunk(Chunk* chunk, const char* name) {
	printf("== %s ==\n", name);

	for (int offset = 0; offset < chunk->code.size();) {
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
		case OP_CONCATENATE:
			return simpleInstruction("OP_CONCATENATE", offset);
		case OP_ADD_TAGGED:
			return simpleInstruction("OP_ADD_TAGGED", offset);
		case OP_SUBTRACT_TAGGED:
			return simpleInstruction("OP_SUBTRACT_TAGGED", offset);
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
		case OP_EQUAL_INT:
			return simpleInstruction("OP_EQUAL_INT", offset);
		case OP_EQUAL_FLOAT:
			return simpleInstruction("OP_EQUAL_FLOAT", offset);
		case OP_EQUAL_STRING:
			return simpleInstruction("OP_EQUAL_STRING", offset);
		case OP_EQUAL_TAGGED:
			return simpleInstruction("OP_EQUAL_TAGGED", offset);
		case OP_LESS_INT:
			return simpleInstruction("OP_LESS_INT", offset);
		case OP_LESS_FLOAT:
			return simpleInstruction("OP_LESS_FLOAT", offset);
		case OP_LESS_TAGGED:
			return simpleInstruction("OP_GREATER_TAGGED", offset);
		case OP_GREATER_INT:
			return simpleInstruction("OP_GREATER_INT", offset);
		case OP_GREATER_FLOAT:
			return simpleInstruction("OP_GREATER_FLOAT", offset);
		case OP_GREATER_TAGGED:
			return simpleInstruction("OP_GREATER_TAGGED", offset);
		case OP_MARK_OBJECT_STACK_SLOT:
			return simpleInstruction("OP_MARK_OBJECT_STACK_SLOT", offset);
		case OP_PRINT:
			return simpleInstruction("OP_PRINT", offset);
		case OP_DUPLICATE:
			return simpleInstruction("OP_DUPLICATE", offset);
		case OP_POP:
			return simpleInstruction("OP_POP", offset);
		case OP_DUPLICATE_LAMBDA:
			return simpleInstruction("OP_DUPLICATE_LAMBDA", offset);
		case OP_FREEZE_TO_LAMBDA:
			return simpleInstruction("OP_FREEZE_TO_LAMBDA", offset);
		case OP_FREEZE_CLASS_INSTANCE_TO_LAMBDA:
			return simpleInstruction("OP_FREEZE_CLASS_INSTANCE_TO_LAMBDA", offset);
    	case OP_SET:
			return simpleInstruction("OP_SET", offset);
    	case OP_SET_MEMBER:
			return simpleInstruction("OP_SET_MEMBER", offset);
    	case OP_ADD_FUNC_STACK_OFFSET:
			return simpleInstruction("OP_ADD_FUNC_STACK_OFFSET", offset);
    	case OP_GET_IN_PLACE:
			return simpleInstruction("OP_GET_IN_PLACE", offset);
    	case OP_GET_OBJECT:
			return simpleInstruction("OP_GET_OBJECT", offset);
    	case OP_GET_MEMBER:
			return simpleInstruction("OP_GET_MEMBER", offset);
    	case OP_CALL:
			return simpleInstruction("OP_CALL", offset);
		case OP_CREATE_CLASS_INSTANCE:
			return simpleInstruction("OP_CREATE_CLASS_INSTANCE", offset);
    	case OP_END_BLOCK:
			return endBlockInstruction("OP_END_BLOCK", chunk, offset);
    	case OP_GOTO_COND:
			return gotoCondInstruction("OP_GOTO_COND", chunk, offset);
    	case OP_GOTO_NO_COND:
			return gotoNoCondInstruction("OP_GOTO_NO_COND", chunk, offset);
		case OP_CONVERT_STATIC:
			return doubleTagInstruction("OP_CONVERT_STATIC", chunk, offset);
		case OP_DETAG_AS:
			return singleTagInstruction("OP_DETAG_AS", chunk, offset);
		case OP_TAG:
			return singleTagInstruction("OP_TAG", chunk, offset);
		case OP_RETURN:
			return returnInstruction("OP_RETURN", chunk, offset);
		case OP_RETURN_VALUE:
			return returnInstruction("OP_RETURN_VALUE", chunk, offset);
		default:
			printf("Unknown opcode %d\n", instruction);
			return offset + 1;
	}
}