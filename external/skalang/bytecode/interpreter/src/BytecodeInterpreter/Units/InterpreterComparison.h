#pragma once
#include "BytecodeInterpreter/BytecodeExecutionContext.h"

namespace ska {
	namespace bytecode {
		// The difference a comparison tests (the result of SUB_I, SUB_D or a CMP command) : its sign, -1, 0 or 1
		inline int ComparisonSign(const ExecutionContext& context, const Operand& difference) {
			const auto value = context.getCell(difference);
			if (value.is<double>()) {
				const auto number = value.nodeval<double>();
				return number > 0. ? 1 : (number < 0. ? -1 : 0);
			}
			const auto number = value.nodeval<ska::Integer>();
			return number > 0 ? 1 : (number < 0 ? -1 : 0);
		}
	}
}
