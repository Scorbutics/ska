#include <array>
#include "Graphic/__internalConfig/LoggerConfig.h"
#include "Core/Exceptions/IllegalArgumentException.h"
#include "Core/Exceptions/ExceptionTrigger.h"
#include "SDLRenderer.h"
#include "Core/Dev/DevConsole.h"
#include "SDLImageLibrary.h"
#include "Logging/Logger.h"
#include "SDLWindow.h"
#include "AnimatedTexture.h"
#include "SDL_RectConverter.h"
#include <cassert>
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include "SDL_PointConverter.h"
#include "Core/SDLLibrary.h"
#include "Shader.h"
#include <string>
#include "Core/Draw/FrameClock.h"
#include "Core/Utils/TimeUtils.h"

ska::SDLRenderer::SDLRenderer(SDLWindow& window) :
    m_renderer(nullptr),
	m_window(window) {
}

void ska::SDLRenderer::setRenderColor(const ska::Color & c) {
	m_currentRenderColor = c;
	SDLLibrary::get().setRenderDrawColor(*m_renderer, c.r, c.g, c.b, c.a);
}

void ska::SDLRenderer::load(SDL_Window* window) {
    if(m_renderer != nullptr) {
        free();
    }

	const auto& sdl = SDLLibrary::get();
	// The "gpu" driver runs the shaders : chosen first, unless SDL_RENDER_DRIVER asks for another one
	if (std::getenv("SDL_RENDER_DRIVER") == nullptr) {
		m_renderer = sdl.createRenderer(*window, "gpu");
		if (m_renderer == nullptr) {
			SLOG(LogLevel::Warn) << "No \"gpu\" renderer (" << sdl.getError() << ") : the shaders cannot be used";
		}
	}
	if (m_renderer == nullptr) {
		m_renderer = sdl.createRenderer(*window, nullptr);
	}

    if(m_renderer == nullptr) {
		SLOG(LogLevel::Error) << "Erreur lors de la creation de la fenetre SDL (renderer) : " << sdl.getError();
        ExceptionTrigger<IllegalArgumentException>("Bad instanciation : renderer cannot be null");
    }
	SLOG(LogLevel::Info) << "Renderer : " << sdl.rendererName(*m_renderer);
	// The frames at the pace of the display (V-sync), else the game loop waits (FrameClock::Pacing). As fast as possible
	// with SKA_VSYNC=0 (to measure) or SKA_FIXED_STEP ; SKA_VSYNC=wait : the wait without V-sync (a driver with a broken one) (the agents, the replays : the logic steps are not real time)
#if defined(__EMSCRIPTEN__)
	// The browser calls a frame at each refresh of the display
	FrameClock::setPacing(FrameClock::Pacing::Display);
#else
	const auto* vsync = std::getenv("SKA_VSYNC");
	if ((vsync != nullptr && std::string{ vsync } == "0") || TimeUtils::fixedStep()) {
		FrameClock::setPacing(FrameClock::Pacing::None);
		SLOG(LogLevel::Info) << "Frames : not paced";
	} else if (vsync != nullptr && std::string{ vsync } == "wait") {
		FrameClock::setPacing(FrameClock::Pacing::Wait);
		SLOG(LogLevel::Info) << "Frames : " << FrameClock::FallbackFrameTime << " ms a frame at least (SKA_VSYNC=wait)";
	} else if (sdl.setRenderVSync(*m_renderer, 1) == 0) {
		FrameClock::setPacing(FrameClock::Pacing::Display);
		// (Its rate : each frame stays a whole number of refreshes, GameCore::run)
		FrameClock::setRefresh(sdl.refreshRate(*window));
		SLOG(LogLevel::Info) << "Frames : V-sync, the display at " << FrameClock::refresh() << " Hz";
	} else {
		FrameClock::setPacing(FrameClock::Pacing::Wait);
		SLOG(LogLevel::Info) << "Frames : no V-sync (" << sdl.getError() << "), " << FrameClock::FallbackFrameTime << " ms a frame at least";
	}
#endif
	setRenderColor(ska::Color(0xFF, 0xFF, 0xFF, 0xFF));
}

SDL_Renderer * ska::SDLRenderer::unwrap() const {
	return m_renderer;
}

void ska::SDLRenderer::renderClear() const {
	SDLLibrary::get().renderClear(*m_renderer);
}

void ska::SDLRenderer::renderPresent() const {
	SDLLibrary::get().renderPresent(*m_renderer);
}

SDL_Texture* ska::SDLRenderer::createTextureFromSurface(const SDLSurface& s) const {
    return SDLLibrary::get().createTextureFromSurface(*m_renderer, *s.m_surface);
}

void ska::SDLRenderer::drawColorPoint(const Color& c, const Point<int>& pos) const {
	SDLLibrary::get().setRenderDrawColor(*m_renderer, c.r, c.g, c.b, c.a);
	SDLLibrary::get().renderDrawPoint(*m_renderer, pos.x, pos.y);
	SDLLibrary::get().setRenderDrawColor(*m_renderer, m_currentRenderColor.r, m_currentRenderColor.g, m_currentRenderColor.b, m_currentRenderColor.a);
}

void ska::SDLRenderer::drawColorRect(const Color& c, const Rectangle& r) const {
	SDLLibrary::get().setRenderDrawColor(*m_renderer, c.r, c.g, c.b, c.a);
	auto rNative = ToSDL_Rect(r);
	SDLLibrary::get().renderFillRect(*m_renderer, &rNative);
	SDLLibrary::get().setRenderDrawColor(*m_renderer, m_currentRenderColor.r, m_currentRenderColor.g, m_currentRenderColor.b, m_currentRenderColor.a);
}

namespace {
	// SDL_ComposeCustomBlendMode(ZERO, ONE, ADD, ONE, ZERO, ADD) : the colors of the target, the alpha of the drawing (its value
	// is a part of the ABI of SDL3, SDL is loaded at run time)
	constexpr auto AlphaOnly = 0x1U | (0x1U << 4) | (0x2U << 8) | (0x1U << 16) | (0x2U << 20) | (0x1U << 24);
}

void ska::SDLRenderer::drawAlphaRects(const std::vector<std::pair<unsigned char, Rectangle>>& rects) const {
	if (rects.empty()) {
		return;
	}
	// (Kept from a frame to the next)
	static auto vertices = std::vector<SDL_Vertex>{};
	static auto indices = std::vector<int>{};
	vertices.clear();
	indices.clear();
	for (const auto& [alpha, r] : rects) {
		const auto first = static_cast<int>(vertices.size());
		const auto color = SDL_FColor{ 0.F, 0.F, 0.F, static_cast<float>(alpha) / 255.F };
		const auto x = static_cast<float>(r.x), y = static_cast<float>(r.y), right = static_cast<float>(r.x + r.w), bottom = static_cast<float>(r.y + r.h);
		for (const auto& corner : { SDL_FPoint{ x, y }, SDL_FPoint{ right, y }, SDL_FPoint{ right, bottom }, SDL_FPoint{ x, bottom } }) {
			vertices.push_back(SDL_Vertex{ corner, color, SDL_FPoint{ 0.F, 0.F } });
		}
		for (const auto corner : { 0, 1, 2, 0, 2, 3 }) {
			indices.push_back(first + corner);
		}
	}
	const auto& sdl = SDLLibrary::get();
	sdl.setRenderDrawBlendMode(*m_renderer, static_cast<SDL_BlendMode>(AlphaOnly));
	sdl.renderColorGeometry(*m_renderer, vertices.data(), static_cast<int>(vertices.size()), indices.data(), static_cast<int>(indices.size()));
	sdl.setRenderDrawBlendMode(*m_renderer, SDL_BLENDMODE_NONE);
}

void ska::SDLRenderer::drawAlphaRect(const unsigned char alpha, const Rectangle& r) const {
	const auto& sdl = SDLLibrary::get();
	sdl.setRenderDrawBlendMode(*m_renderer, static_cast<SDL_BlendMode>(AlphaOnly));
	drawColorRect(Color(0, 0, 0, alpha), r);
	sdl.setRenderDrawBlendMode(*m_renderer, SDL_BLENDMODE_NONE);
}

void ska::SDLRenderer::drawColorLine(const Color& c, const Point<int>& p1, const Point<int>& p2) const {
	SDLLibrary::get().setRenderDrawColor(*m_renderer, c.r, c.g, c.b, c.a);
	SDLLibrary::get().renderDrawLine(*m_renderer, p1.x, p1.y, p2.x, p2.y);
	SDLLibrary::get().setRenderDrawColor(*m_renderer, m_currentRenderColor.r, m_currentRenderColor.g, m_currentRenderColor.b, m_currentRenderColor.a);
}

void ska::SDLRenderer::free() {
	if (m_screenTarget != nullptr) {
		SDLLibrary::get().destroyTexture(m_screenTarget);
		m_screenTarget = nullptr;
	}
	if (m_worldTarget != nullptr) {
		SDLLibrary::get().destroyTexture(m_worldTarget);
		m_worldTarget = nullptr;
	}
	SDLLibrary::get().destroyRenderer(m_renderer);
	m_renderer = nullptr;
}

void ska::SDLRenderer::setScreenShader(const Shader* shader) {
	// From the next frame (it can be changed while a frame is drawn)
	m_screenShader = shader;
}

void ska::SDLRenderer::beginWorld(float zoom) {
	const auto& sdl = SDLLibrary::get();
	// (Not a number, or none : the world in one pixel stretched to the screen, black : drawn as it is instead)
	if (!std::isfinite(zoom) || zoom <= 0.F) {
		static auto told = false;
		if (!told) {
			told = true;
			SLOG(LogLevel::Error) << "Renderer : the world zoom " << zoom << " is not a zoom, the world drawn without it";
		}
		zoom = 1.F;
	}
	const auto width = std::max(1, static_cast<int>(std::ceil(static_cast<float>(m_window.getWidth()) / zoom)));
	const auto height = std::max(1, static_cast<int>(std::ceil(static_cast<float>(m_window.getHeight()) / zoom)));
	// A zoom changing at each frame (a moving camera) does not create a texture at each frame : the texture only grows
	// (with a margin), the world is drawn in its top left part
	if (m_worldTarget == nullptr || width > m_worldTargetWidth || height > m_worldTargetHeight) {
		if (m_worldTarget != nullptr) {
			sdl.destroyTexture(m_worldTarget);
		}
		const auto targetWidth = std::max(width, m_worldTargetWidth) + 64;
		const auto targetHeight = std::max(height, m_worldTargetHeight) + 64;
		m_worldTarget = createTextureTarget(static_cast<unsigned int>(targetWidth), static_cast<unsigned int>(targetHeight));
		if (m_worldTarget == nullptr) {
			m_worldTargetWidth = m_worldTargetHeight = 0;
			return;
		}
		// Pixel art : sharp when it is stretched, without stairs between the pixels
		sdl.setTextureScaleMode(*m_worldTarget, SDL_SCALEMODE_PIXELART);
		// The world covers the screen : its alpha is a mask for its shader only (drawAlphaRect)
		sdl.setTextureBlendMode(*m_worldTarget, SDL_BLENDMODE_NONE);
		m_worldTargetWidth = targetWidth;
		m_worldTargetHeight = targetHeight;
	}
	m_worldArea = SDL_Rect{ 0, 0, width, height };
	sdl.setRenderTarget(*m_renderer, m_worldTarget);
	sdl.setRenderDrawColor(*m_renderer, 0, 0, 0, 255);
	renderClear();
	sdl.setRenderDrawColor(*m_renderer, m_currentRenderColor.r, m_currentRenderColor.g, m_currentRenderColor.b, m_currentRenderColor.a);
	m_inWorld = true;
}

void ska::SDLRenderer::endWorld() {
	if (!m_inWorld || m_worldTarget == nullptr) {
		return;
	}
	m_inWorld = false;
	const auto& sdl = SDLLibrary::get();
	sdl.setRenderTarget(*m_renderer, m_frameInTarget ? m_screenTarget : nullptr);
#ifdef __EMSCRIPTEN__
	if (m_worldShader != nullptr && drawThroughWeb(*m_worldTarget, &m_worldArea, *m_worldShader, m_frameInTarget ? m_screenTarget : nullptr)) {
		return;
	}
#endif
	// Through the world shader (as it is when it cannot be used)
	auto* state = m_worldShader != nullptr ? m_worldShader->use(*m_renderer) : nullptr;
	if (state != nullptr) {
		sdl.setGPURenderState(*m_renderer, state);
	}
	sdl.renderCopy(*m_renderer, *m_worldTarget, &m_worldArea, nullptr);
	if (state != nullptr) {
		sdl.setGPURenderState(*m_renderer, nullptr);
	}
}

void ska::SDLRenderer::prepareScreenTarget() const {
	// The frame is drawn in a texture of the size of the window
	const auto& sdl = SDLLibrary::get();
	const auto width = static_cast<int>(m_window.getWidth());
	const auto height = static_cast<int>(m_window.getHeight());
	if (m_screenTarget == nullptr || width != m_screenTargetWidth || height != m_screenTargetHeight) {
		if (m_screenTarget != nullptr) {
			sdl.destroyTexture(m_screenTarget);
		}
		m_screenTarget = createTextureTarget(static_cast<unsigned int>(width), static_cast<unsigned int>(height));
		m_screenTargetWidth = width;
		m_screenTargetHeight = height;
	}
	sdl.setRenderTarget(*m_renderer, m_screenTarget);
}

void ska::SDLRenderer::update() const {
	assert(m_renderer != nullptr && "Renderer is not loaded");
	const auto& sdl = SDLLibrary::get();
	if (m_frameInTarget) {
		// The frame, drawn in the texture, goes on the screen through the shader (as it is when it cannot be used)
#ifdef __EMSCRIPTEN__
		sdl.setRenderTarget(*m_renderer, nullptr);
		renderClear();
		const auto web = m_screenShader != nullptr && drawThroughWeb(*m_screenTarget, nullptr, *m_screenShader, nullptr);
		if (!web) {
			sdl.renderCopy(*m_renderer, *m_screenTarget, nullptr, nullptr);
		}
#else
		auto* state = m_screenShader != nullptr ? m_screenShader->use(*m_renderer) : nullptr;
		sdl.setRenderTarget(*m_renderer, nullptr);
		renderClear();
		if (state != nullptr) {
			sdl.setGPURenderState(*m_renderer, state);
		}
		sdl.renderCopy(*m_renderer, *m_screenTarget, nullptr, nullptr);
		if (state != nullptr) {
			sdl.setGPURenderState(*m_renderer, nullptr);
		}
#endif
	}
	takeConsoleShots();
	renderPresent();
	m_frameInTarget = m_screenShader != nullptr;
	if (m_frameInTarget) {
		prepareScreenTarget();
	} else if (m_screenTarget != nullptr) {
		sdl.destroyTexture(m_screenTarget);
		m_screenTarget = nullptr;
	}
	renderClear();
}

void ska::SDLRenderer::load() {
	load(m_window.getInstance());
}

SDL_Texture* ska::SDLRenderer::createTextureTarget(const unsigned int width, const unsigned int height) const {
	assert(m_renderer != nullptr && "Renderer is not loaded");
	const auto& sdl = ska::SDLLibrary::get();
#ifdef __EMSCRIPTEN__
	// The bytes of WebGL (RGBA in memory) : sampled as they are by the shaders (drawThroughWeb)
	constexpr auto format = SDL_PIXELFORMAT_ABGR8888;
#else
	constexpr auto format = SDL_PIXELFORMAT_RGBA8888;
#endif
	auto* texture = sdl.createTexture(*m_renderer, format, SDL_TEXTUREACCESS_TARGET, static_cast<int>(width), static_cast<int>(height));
	if (texture != nullptr) {
		// SDL3 does not clear a new texture (its memory can hold old drawings) : it starts transparent
		auto* previous = sdl.getRenderTarget(*m_renderer);
		sdl.setRenderTarget(*m_renderer, texture);
		sdl.setRenderDrawColor(*m_renderer, 0, 0, 0, 0);
		sdl.renderClear(*m_renderer);
		sdl.setRenderTarget(*m_renderer, previous);
		sdl.setRenderDrawColor(*m_renderer, m_currentRenderColor.r, m_currentRenderColor.g, m_currentRenderColor.b, m_currentRenderColor.a);
	}
	return texture;
}

void ska::SDLRenderer::setRenderDrawBlendMode(int blendMode) {
	assert(m_renderer != nullptr && "Renderer is not loaded");
	ska::SDLLibrary::get().setRenderDrawBlendMode(*m_renderer, static_cast<SDL_BlendMode>(blendMode));
}

void ska::SDLRenderer::setRenderTarget(Texture* t) {
	assert(m_renderer != nullptr && "Renderer is not loaded");
	if (t != nullptr && t->getInstance() != nullptr) {
		t->getInstance()->asTarget(*m_renderer);
	} else {
		// Back to the frame : the world zoomed, the screen, or the texture of the post-processing
		ska::SDLLibrary::get().setRenderTarget(*m_renderer, m_inWorld ? m_worldTarget : (m_frameInTarget ? m_screenTarget : nullptr));
	}
}

void ska::SDLRenderer::render(const Texture& t, int posX, int posY, Rectangle const* clip, double angle, Point<int> const* rotationCenter) const {
	auto instance = t.getInstance();
	if (instance != nullptr) {
		instance->load(*this);

		auto destBuf = SDL_Rect{ posX, posY, static_cast<int>(t.getWidth()), static_cast<int>(t.getHeight()) };

		if (clip != nullptr) {
			destBuf.w = clip->w;
			destBuf.h = clip->h;
		}

		SDL_Rect rClip{};
		if (clip != nullptr) { rClip = ToSDL_Rect(*clip); }
		SDL_Point pRotationCenter;
		if(rotationCenter != nullptr) { pRotationCenter = ToSDL_Point(*rotationCenter); }
		if (m_effect == nullptr) {
			SDLLibrary::get().renderCopyEx(*m_renderer, *instance->m_texture, clip != nullptr ? &rClip : nullptr, &destBuf, angle, rotationCenter != nullptr ? &pRotationCenter : nullptr, SDL_FLIP_NONE);
			return;
		}

		// An effect on this drawing only : the texture is shared, its modes are restored after
		const auto& effect = *m_effect;
		auto* texture = instance->m_texture;
		const auto width = static_cast<int>(destBuf.w * effect.scaleX + 0.5F);
		const auto height = static_cast<int>(destBuf.h * effect.scaleY + 0.5F);
		destBuf.x += (destBuf.w - width) / 2;
		destBuf.y += effect.anchorBottom ? destBuf.h - height : (destBuf.h - height) / 2;
		destBuf.w = width;
		destBuf.h = height;
		destBuf.x += effect.offsetX;
		destBuf.y += effect.offsetY;
		// The bottom of the texture not drawn : the part of the source and of the destination under the crop line
		auto cropped = clip != nullptr;
		if (effect.cropBottom > 0) {
			if (!cropped) {
				rClip = SDL_Rect{ 0, 0, static_cast<int>(t.getWidth()), static_cast<int>(t.getHeight()) };
				cropped = true;
			}
			const auto sourceHeight = rClip.h;
			const auto crop = std::min(effect.cropBottom, sourceHeight);
			if (crop >= sourceHeight) {
				return;
			}
			rClip.h -= crop;
			destBuf.h = static_cast<int>(static_cast<float>(destBuf.h) * static_cast<float>(rClip.h) / static_cast<float>(sourceHeight) + 0.5F);
		}

		const auto& sdl = SDLLibrary::get();
		auto clipPointer = cropped ? &rClip : nullptr;
		auto centerPointer = rotationCenter != nullptr ? &pRotationCenter : nullptr;
		Uint8 red = 255, green = 255, blue = 255, alpha = 255;
		auto blendMode = SDL_BLENDMODE_BLEND;
		sdl.getTextureColorMod(*texture, &red, &green, &blue);
		sdl.getTextureAlphaMod(*texture, &alpha);
		sdl.getTextureBlendMode(*texture, &blendMode);
		sdl.setTextureColorMod(*texture, static_cast<Uint8>(red * effect.red / 255), static_cast<Uint8>(green * effect.green / 255), static_cast<Uint8>(blue * effect.blue / 255));
		sdl.setTextureAlphaMod(*texture, static_cast<Uint8>(alpha * effect.alpha / 255));
		if (blendMode == SDL_BLENDMODE_NONE) {
			sdl.setTextureBlendMode(*texture, SDL_BLENDMODE_BLEND);
		}
		auto scaleMode = SDL_SCALEMODE_LINEAR;
		if (effect.pixelArt) {
			sdl.getTextureScaleMode(*texture, &scaleMode);
			sdl.setTextureScaleMode(*texture, SDL_SCALEMODE_PIXELART);
		}
		auto* shaderState = effect.shader == nullptr ? nullptr : (effect.shaderParameterCount > 0 ?
			effect.shader->use(*m_renderer, effect.shaderParameters, std::min(8u, effect.shaderParameterCount) * sizeof(float)) :
			effect.shader->use(*m_renderer));
		if (shaderState != nullptr) {
			sdl.setGPURenderState(*m_renderer, shaderState);
		}
		sdl.renderCopyEx(*m_renderer, *texture, clipPointer, &destBuf, angle, centerPointer, SDL_FLIP_NONE);
		if (shaderState != nullptr) {
			sdl.setGPURenderState(*m_renderer, nullptr);
		}
		if (effect.flash > 0) {
			// Added twice over the drawing : its colors go to white
			sdl.setTextureBlendMode(*texture, SDL_BLENDMODE_ADD);
			sdl.setTextureColorMod(*texture, 255, 255, 255);
			sdl.setTextureAlphaMod(*texture, static_cast<Uint8>(effect.flash * effect.alpha / 255));
			sdl.renderCopyEx(*m_renderer, *texture, clipPointer, &destBuf, angle, centerPointer, SDL_FLIP_NONE);
			sdl.renderCopyEx(*m_renderer, *texture, clipPointer, &destBuf, angle, centerPointer, SDL_FLIP_NONE);
		}
		sdl.setTextureColorMod(*texture, red, green, blue);
		sdl.setTextureAlphaMod(*texture, alpha);
		if (effect.pixelArt) {
			sdl.setTextureScaleMode(*texture, scaleMode);
		}
		sdl.setTextureBlendMode(*texture, blendMode);
	}
}

void ska::SDLRenderer::renderFaded(const Texture& t, const int x, const int y, const Rectangle& clip, const std::uint8_t (&alphas)[4]) const {
	auto instance = t.getInstance();
	if (instance == nullptr) {
		return;
	}
	instance->load(*this);
	const auto width = static_cast<float>(t.getWidth());
	const auto height = static_cast<float>(t.getHeight());
	if (instance->m_texture == nullptr || width <= 0.F || height <= 0.F) {
		return;
	}
	auto vertices = std::array<SDL_Vertex, 4>{};
	for (auto k = 0U; k < 4U; k++) {
		const auto right = k == 1U || k == 2U ? clip.w : 0;
		const auto bottom = k >= 2U ? clip.h : 0;
		vertices[k].position = SDL_FPoint{ static_cast<float>(x + right), static_cast<float>(y + bottom) };
		vertices[k].tex_coord = SDL_FPoint{ static_cast<float>(clip.x + right) / width, static_cast<float>(clip.y + bottom) / height };
		vertices[k].color = SDL_FColor{ 1.F, 1.F, 1.F, static_cast<float>(alphas[k]) / 255.F };
	}
	constexpr int Indices[6] = { 0, 1, 2, 0, 2, 3 };
	SDLLibrary::get().renderGeometry(*m_renderer, *instance->m_texture, vertices.data(), 4, Indices, 6);
}

void ska::SDLRenderer::renderRegion(const Texture& t, const float x, const float y, const float w, const float h, const Rectangle& destination) const {
	auto instance = t.getInstance();
	if (instance == nullptr) {
		return;
	}
	instance->load(*this);
	const auto source = SDL_FRect{ x, y, w, h };
	const auto target = SDL_FRect{ static_cast<float>(destination.x), static_cast<float>(destination.y), static_cast<float>(destination.w), static_cast<float>(destination.h) };
	SDLLibrary::get().renderCopyF(*m_renderer, *instance->m_texture, source, target);
}

void ska::SDLRenderer::render(const AnimatedTexture& at, int posX, int posY, Rectangle const* clip, double angle, Point<int> const* rotationCenter) const {
	at.refresh();

	auto tmp = at.m_anim.getCurrentFrame();

	render(at.m_sprite, posX + at.m_relativePos.x, posY + at.m_relativePos.y, &tmp, angle, rotationCenter);


}

ska::SDLRenderer::~SDLRenderer() {
    free();
}

void ska::SDLRenderer::takeConsoleShots() const {
	auto& console = DevConsole::get();
	if (!console.shotRequested()) {
		return;
	}
	// The frame as it is shown : the screen (the window target), after the screen shader
	const auto& sdl = SDLLibrary::get();
	auto* frame = sdl.readPixels(*m_renderer, nullptr);
	const auto readError = frame == nullptr ? std::string{ sdl.getError() } : std::string{};
	console.takeShots(frame, [](SDL_Surface& surface, const std::string& path, std::string& error) {
		if (!SDLImageLibrary::get().savePNG(surface, path)) {
			error = SDLLibrary::get().getError();
			return false;
		}
		return true;
	}, readError);
	if (frame != nullptr) {
		sdl.freeSurface(frame);
	}
}

#ifdef __EMSCRIPTEN__
#include <GLES2/gl2.h>

bool ska::SDLRenderer::drawThroughWeb(SDL_Texture& texture, const SDL_Rect* area, const Shader& shader, SDL_Texture* target) const {
	const auto program = shader.webProgram();
	if (program == 0) {
		return false;
	}
	// What SDL was given is drawn first ; SDL sets its state again at its next drawing (its program, its texture, its
	// blending, its viewport, its clipping : SDL_FlushRenderer forgets them)
	SDL_FlushRenderer(m_renderer);
	const auto glTexture = static_cast<GLuint>(SDL_GetNumberProperty(SDL_GetTextureProperties(&texture), SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_NUMBER, 0));
	if (glTexture == 0) {
		return false;
	}
	auto textureWidth = 0.F, textureHeight = 0.F;
	SDL_GetTextureSize(&texture, &textureWidth, &textureHeight);
	auto width = 0, height = 0;
	if (target != nullptr) {
		auto w = 0.F, h = 0.F;
		SDL_GetTextureSize(target, &w, &h);
		width = static_cast<int>(w);
		height = static_cast<int>(h);
	} else {
		SDL_GetCurrentRenderOutputSize(m_renderer, &width, &height);
	}
	const auto source = area != nullptr ? *area : SDL_Rect{ 0, 0, static_cast<int>(textureWidth), static_cast<int>(textureHeight) };
	const auto u0 = static_cast<float>(source.x) / textureWidth;
	const auto u1 = static_cast<float>(source.x + source.w) / textureWidth;
	// The textures of SDL hold their first row at v = 0 (the top of the image) ; the window has its top at y = 1, a
	// texture target (SDL draws in it upside down) at y = -1
	const auto vTop = static_cast<float>(source.y) / textureHeight;
	const auto vBottom = static_cast<float>(source.y + source.h) / textureHeight;
	const auto top = target != nullptr ? -1.F : 1.F;
	const float vertices[] = {
		-1.F, top, u0, vTop,
		1.F, top, u1, vTop,
		-1.F, -top, u0, vBottom,
		1.F, -top, u1, vBottom,
	};
	static GLuint buffer = 0;
	if (buffer == 0) {
		glGenBuffers(1, &buffer);
	}
	glViewport(0, 0, width, height);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_BLEND);
	glUseProgram(program);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, glTexture);
	shader.applyWebUniforms(textureWidth, textureHeight);
	glBindBuffer(GL_ARRAY_BUFFER, buffer);
	glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STREAM_DRAW);
	// The attributes of SDL : its color (1) left out of this drawing, given back after
	glDisableVertexAttribArray(1);
	glEnableVertexAttribArray(0);
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<const void*>(2 * sizeof(float)));
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	glEnableVertexAttribArray(1);
	return true;
}
#else
bool ska::SDLRenderer::drawThroughWeb(SDL_Texture&, const SDL_Rect*, const Shader&, SDL_Texture*) const {
	return false;
}
#endif
