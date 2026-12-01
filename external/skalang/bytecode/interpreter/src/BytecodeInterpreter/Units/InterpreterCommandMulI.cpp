#include "InterpreterCommandMulI.h"

SKALANG_BYTECODE_INTERPRETER_COMMAND_DECLARE(MUL_I)(ExecutionContext& context, const Operand& left, const Operand& right) {
  return context.get<ska::Integer>(left) * context.get<ska::Integer>(right);
}
