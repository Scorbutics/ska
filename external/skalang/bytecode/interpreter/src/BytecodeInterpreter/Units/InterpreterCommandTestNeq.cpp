#include "InterpreterCommandTestNeq.h"
#include "InterpreterComparison.h"

SKALANG_BYTECODE_INTERPRETER_COMMAND_DECLARE(TEST_NEQ)(ExecutionContext& context, const Operand& left, const Operand& right) {
  return ComparisonSign(context, left) != 0;
}
