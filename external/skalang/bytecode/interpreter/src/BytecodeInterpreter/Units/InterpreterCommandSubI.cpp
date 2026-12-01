#include "InterpreterCommandSubI.h"

SKALANG_BYTECODE_INTERPRETER_COMMAND_DECLARE(SUB_I)(ExecutionContext& context, const Operand& left, const Operand& right) {
  return context.get<ska::Integer>(left) - context.get<ska::Integer>(right);
}
