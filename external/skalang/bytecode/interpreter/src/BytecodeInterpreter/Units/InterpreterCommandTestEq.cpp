#include "InterpreterCommandTestEq.h"
#include "InterpreterComparison.h"

SKALANG_BYTECODE_INTERPRETER_COMMAND_DECLARE(TEST_EQ)(ExecutionContext& context, const Operand& left, const Operand& right) {
  return ComparisonSign(context, left) == 0;
}
