#include <doctest.h>
#include <sstream>
#include "World/GroundPictures.h"
#include "World/TileWorldLoaderAggregate.h"

TEST_CASE("[GroundPictures]") {
	SUBCASE("A line each, the others skipped") {
		auto in = std::istringstream{ "0 13 ./a.png\n\nno picture\n17 26 ./b.png\n" };
		const auto pictures = ska::ReadGroundPictures(in);
		REQUIRE(pictures.size() == 2);
		CHECK(pictures[0].block.y == 13);
		CHECK(pictures[0].image == "./a.png");
		CHECK(pictures[1].block.x == 17);
		CHECK(pictures[1].image == "./b.png");
	}

	SUBCASE("Between the ground and the layer above") {
		using Aggregate = ska::TileWorldLoaderAggregate;
		CHECK(Aggregate::FlatLayersPriority < Aggregate::GroundPicturesPriority);
		CHECK(Aggregate::GroundPicturesPriority < Aggregate::GroundEffectsPriority);
		CHECK(Aggregate::GroundEffectsPriority < Aggregate::FlatLayersPriority + Aggregate::FlatLayersStep);
	}
}
