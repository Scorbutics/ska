#include "TextScale.h"
#include <utility>

namespace {
	std::function<unsigned int(unsigned int)>& Sizing() {
		static auto sizing = std::function<unsigned int(unsigned int)>{};
		return sizing;
	}
}

void ska::ui::setTextSize(std::function<unsigned int(unsigned int)> size) {
	Sizing() = std::move(size);
}

unsigned int ska::ui::textSize(unsigned int size) {
	return Sizing() ? Sizing()(size) : size;
}
