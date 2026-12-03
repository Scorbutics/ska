#pragma once
#include <cstdint>
#include <utility>
#include <vector>

#include "../Rectangle.h"
#include "../Point.h"
#include "Color.h"

extern "C" {
	struct SDL_Texture;
	typedef struct SDL_Texture SDL_Texture;
}

namespace ska {
	class Shader;
	class AnimatedTexture;
	class SDLTexture;
	class SDLSurface;
	class Texture;

	/**
	 * \brief Changes of a drawing (ex : a sprite hit in a battle) : color, transparency, white flash, scale.
	 * The texture is not changed (the textures are shared) : the renderer applies the effect to one drawing.
	 */
	struct RenderEffect {
		// Multiplies the colors of the texture (255 : unchanged)
		unsigned char red = 255;
		unsigned char green = 255;
		unsigned char blue = 255;
		unsigned char alpha = 255;
		// Brightens the texture to white (0 : none, 255 : the strongest)
		unsigned char flash = 0;
		// Scale of the drawing, around its anchor : the bottom center (a sprite on the ground), or its center
		float scaleX = 1.F;
		float scaleY = 1.F;
		bool anchorBottom = true;
		// Moves the drawing (pixels), ex : a sprite lunging forward
		int offsetX = 0;
		int offsetY = 0;
		// Pixels of the texture not drawn at its bottom (its top stays in place) : ex a character standing in tall grass
		int cropBottom = 0;
		// Stretched as pixel art : its pixels stay sharp (else smoothed : the transparent pixels and, in a tileset, the
		// neighbour tiles show as thin lines at the edges)
		bool pixelArt = false;
		// A fragment shader for this drawing (Graphic/Shader.h), nullptr : none. "shaderParameters" : its uniforms for this
		// drawing only (two vec4 at most, "shaderParameterCount" floats), else the uniforms given to the shader are used.
		// Changing the uniforms between drawings costs a flush of the drawings of the shader
		const Shader* shader = nullptr;
		float shaderParameters[8] = {};
		unsigned int shaderParameterCount = 0;

		bool active() const {
			return red != 255 || green != 255 || blue != 255 || alpha != 255 || flash != 0 || scaleX != 1.F || scaleY != 1.F || offsetX != 0 || offsetY != 0 || cropBottom > 0 || pixelArt || shader != nullptr;
		}
	};

	class Renderer {
	public:
		Renderer() = default;
		virtual ~Renderer() = default;

		virtual void load() {}

		virtual void render(const Texture& t, int posX, int posY, Rectangle const* clip, double angle = 0., Point<int> const* rotationCenter = nullptr) const = 0;
		virtual void render(const AnimatedTexture& at, int x, int y, Rectangle const* clip, double angle = 0., Point<int> const* rotationCenter = nullptr) const = 0;

		// A part of the image of a texture (in its own pixels, whatever the size it is resized to ; fractions allowed : the
		// pixels around it blend in, linear filtering) stretched over a rectangle of the screen
		// A part of an image at a place of the screen, each of its corners with its alpha (top left, top right, bottom right, bottom left)
		virtual void renderFaded(const Texture&, int, int, const Rectangle&, const std::uint8_t (&)[4]) const {}
		virtual void renderRegion(const Texture&, float, float, float, float, const Rectangle&) const {}

		virtual SDL_Texture* createTextureFromSurface(const SDLSurface& surface) const = 0;
		virtual SDL_Texture* createTextureTarget(unsigned int width, unsigned int height) const = 0;
		
		virtual void setRenderTarget(Texture* t) = 0;
		virtual void setRenderDrawBlendMode(int blendMode) = 0;

		virtual void update() const = 0;
		
		virtual void drawColorPoint(const Color& c, const Point<int>& pos) const = 0;
		virtual void drawColorRect(const Color& c, const Rectangle& r) const = 0;
		virtual void drawColorLine(const Color& c, const Point<int>& p1, const Point<int>& p2) const = 0;
		
		// The transparency of the picture set in a rectangle, its colors kept : in the world (beginWorld), a mask for the world
		// shader (the alpha it reads), 255 elsewhere
		virtual void drawAlphaRect(unsigned char, const Rectangle&) const {}
		// As drawAlphaRect for each, in their order : many at once cost much less (one call to draw)
		virtual void drawAlphaRects(const std::vector<std::pair<unsigned char, Rectangle>>& rects) const {
			for (const auto& [alpha, r] : rects) {
				drawAlphaRect(alpha, r);
			}
		}

		// A fragment shader run on the whole screen (post-processing) at each frame, nullptr : none
		virtual void setScreenShader(const Shader*) {}

		// A fragment shader run on the world when it goes on the screen (the interface over it is not), nullptr : none.
		// With it the world is drawn in its texture even when it is not zoomed
		virtual void setWorldShader(const Shader*) {}
		virtual bool hasWorldShader() const { return false; }

		// The world drawn zoomed (the camera, DrawableContainer::setWorldZoom) : its drawings are done in a smaller texture
		// (the size of the screen divided by the zoom), stretched on the screen at the end of the world
		virtual void beginWorld(float) {}
		virtual void endWorld() {}

		// The effect applied to the next renderings, until it is reset (nullptr)
		void setEffect(const RenderEffect* effect) const {
			m_effect = effect != nullptr && effect->active() ? effect : nullptr;
		}

		const Color& getDefaultColor() const {
			return m_defaultColor;
		}

		void setDefaultColor(const Color& c) {
			m_defaultColor = c;
		}

	protected:
		mutable const RenderEffect* m_effect = nullptr;

	private:
		Color m_defaultColor;

	};
}
