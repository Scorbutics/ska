#include "InterpreterCommandModI.h"

SKALANG_BYTECODE_INTERPRETER_COMMAND_DECLARE(MOD_I)(ExecutionContext& context, const Operand& left, const Operand& right) {
  const auto divisor = context.get<ska::Integer>(right);
  if (divisor == 0) {
    throw std::runtime_error("modulo by zero");
  }
  return context.get<ska::Integer>(left) % divisor;
}
