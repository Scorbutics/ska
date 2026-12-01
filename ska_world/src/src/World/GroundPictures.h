#pragma once
#include <istream>
#include <memory>
#include <string>
#include <vector>
#include "Core/Draw/DrawableFixedPriority.h"
#include "Core/Point.h"
#include "Core/Rectangle.h"
#include "Graphic/Texture.h"
#include "LayerRenderable.h"

namespace ska {
	// An image that lies on the ground of a map, its corner on a block
	struct GroundPicture {
		Point<int> block;
		std::string image;
	};
	// A line each : "x y image" (the lines that are not are skipped)
	std::vector<GroundPicture> ReadGroundPictures(std::istream& in);

	// The pictures of the ground of a map : a floor too large or too varied to be tiles. Over the flat tiles of its first layer, under
	// those of the others : the walls and what stands hide them. Loaded when they are first on the screen
	class GroundPictures :
		public LayerRenderable,
		public DrawableFixedPriority {
	public:
		GroundPictures(std::vector<GroundPicture> pictures, unsigned int blockSize, int priority, Point<int> origin = {});
		void graphicUpdate(const Rectangle& cameraPos, DrawableContainer& drawables) override;
		void render(Renderer& renderer) const override;

	private:
		struct Placed {
			GroundPicture picture;
			mutable std::unique_ptr<Texture> texture;
		};
		std::vector<Placed> m_pictures;
		int m_blockSize;
		Point<int> m_origin;
		Rectangle m_camera{};
	};
}
