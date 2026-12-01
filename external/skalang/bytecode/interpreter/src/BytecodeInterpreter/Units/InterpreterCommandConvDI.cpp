#include "InterpreterCommandConvDI.h"

SKALANG_BYTECODE_INTERPRETER_COMMAND_DECLARE(CONV_D_I)(ExecutionContext& context, const Operand& left, const Operand& right) {
  return static_cast<ska::Integer>(context.get<double>(left));
}
