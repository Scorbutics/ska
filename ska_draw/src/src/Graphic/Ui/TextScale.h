#pragma once
#include <functional>

namespace ska {
namespace ui {
	// The size a text of the interface is drawn at : as asked, unless the game says otherwise (bigger on a small screen)
	void setTextSize(std::function<unsigned int(unsigned int)> size);
	unsigned int textSize(unsigned int size);
}
}
