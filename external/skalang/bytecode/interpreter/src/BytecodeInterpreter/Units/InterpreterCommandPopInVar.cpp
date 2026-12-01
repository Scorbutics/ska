#include "InterpreterCommandPopInVar.h"

SKALANG_BYTECODE_INTERPRETER_COMMAND_DECLARE(POP_IN_VAR)(ExecutionContext& context, const Operand& left, const Operand& right) {
	auto result = std::make_shared<NodeValueArrayRaw>();
	context.pop(*result, context.get<ska::Integer>(left));
	context.track(result);
	return result;
}
