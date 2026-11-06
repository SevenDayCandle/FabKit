module;

#include "SDL3/SDL.h"

export module fab.FTextureBlock;

import fab.FUtil;
import fab.ILoadable;
import sdl.SDLHelpers;
import fab.BatchRenderPass;
import sdl.SDLRunner;
import std;

namespace fab {
	/* A wrapper around a texture array that tracks individual textures and delegates them to subscribers */
	export class FTextureBlock : public ILoadable {
	public:
		constexpr static int DEFAULT_LENGTH = 1024;

		class Item : public ILoadable {
		public:
			Item(FTextureBlock& source) : index(source.freeIndex), source(source) {}
			Item(Item&& other) noexcept : index(other.index), source(other.source) {}
			~Item() override = default;

			operator bool() const { return loaded(); }

			inline bool loaded() const { return source && index > -1; }
			inline int uploadSurface(SDL_GPUCopyPass* copyPass, sdl::Surface* surface) const { return source.uploadSurface(copyPass, surface, index); }
			inline void release() const { return source.release(this); }
		protected:
			const int index;
			FTextureBlock& source;
			friend FTextureBlock;
		};

		FTextureBlock(int w, int h, int maxLength = DEFAULT_LENGTH) : texH(h), texW(w), loadables(std::max(1, maxLength)) {}
		FTextureBlock(const FTextureBlock&) = delete;

		FTextureBlock(FTextureBlock&& other) noexcept : texH(other.texH), texW(other.texW), texture(other.texture) {
			other.texture = nullptr;
		}

		~FTextureBlock() override {
			if (sdl::runner::enabled()) {
				FTextureBlock::dispose();
			}
		}

		operator bool() const { return texture != nullptr; }
		operator SDL_GPUTexture*() const { return texture; }

		inline bool loaded() const { return texture != nullptr; }
		inline int getHeight() const { return texH; }
		inline int getWidth() const { return texW; }
		inline int getMaxLength() const { return loadables.size(); }

		template <c_ext<FTextureBlock::Item> T, typename... Args> requires std::constructible_from<T, FTextureBlock&, Args&&...>
		T& create(Args&&... args);
		void dispose() override;
		void release(const FTextureBlock::Item* loadable) const;
		void reload() const override;
		void reload(SDL_GPUCopyPass* copyPass) const override;
		void resize(int maxLength) const;
		void setup() const;
	protected:
		const int texH = 0;
		const int texW = 0;

		int uploadSurface(SDL_GPUCopyPass* copyPass, sdl::Surface* surface) const;
		int uploadSurface(SDL_GPUCopyPass* copyPass, sdl::Surface* surface, int index) const;
	private:
		mutable int freeIndex = 0;
		mutable SDL_GPUTexture* texture = nullptr;
		mutable SDL_GPUTransferBuffer* textureTransferBuffer = nullptr;
		mutable vec<uptr<FTextureBlock::Item>> loadables;

		friend FTextureBlock::Item;
	};

	int FTextureBlock::uploadSurface(SDL_GPUCopyPass* copyPass, sdl::Surface* surface) const {
		int res = uploadSurface(copyPass, surface, freeIndex);
		if (res) {
			while (freeIndex < loadables.size() && loadables[freeIndex] != nullptr) {
				freeIndex += 1;
			}
		}
		return res;
	}

	int FTextureBlock::uploadSurface(SDL_GPUCopyPass* copyPass, sdl::Surface* surface, int index) const {
		sdl::Uint32 w = surface->w;
		sdl::Uint32 h = surface->h;
		if (w != texW || h != texH) {
			sdl::logError("Mismatched dimensions for texture array: %d x %d. Expected %d x %d", w, h, texW, texH);
			return -1;
		}
		if (index >= loadables.size() || index < 0) {
			sdl::logError("Index %d is beyond length limit for texture array: %d", index, loadables.size());
			return -1;
		}
		sdl::runner::uploadTextureForArray(copyPass, surface, texture, textureTransferBuffer, index);
		return index;
	}

	void FTextureBlock::dispose() {
		if (texture) {
			sdl::runner::deviceReleaseTexture(texture);
			texture = nullptr;
		}
		if (textureTransferBuffer) {
			sdl::runner::deviceReleaseTransferBuffer(textureTransferBuffer);
			textureTransferBuffer = nullptr;
		}
		loadables.clear();
		freeIndex = 0;
	}

	/* Releases an item from a particular slot in this block
	 * Note that said item will become invalid after this operation
	 * */
	void FTextureBlock::release(const FTextureBlock::Item* loadable) const {
		if (!loadable) {
			sdl::logError("Tried to release NULL for texture array");
			return;
		}

		if (&loadable->source != this) {
			sdl::logError("Tried to release loadable not belonging to this texture array");
			return;
		}

		int index = loadable->index;
		if (index >= 0 && index < loadables.size()) {
			loadables[index] = nullptr;
			if (index < freeIndex) {
				freeIndex = index;
			}
		}
		else {
			sdl::logError("Tried to release loadable with out-of-bound index for texture array at index %d", index);
		}
	}

	void FTextureBlock::reload() const {
		SDL_GPUCommandBuffer* uploadCmdBuf = sdl::runner::deviceAcquireCommandBuffer();
		SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(uploadCmdBuf);
		reload(copyPass);
		SDL_EndGPUCopyPass(copyPass);
		SDL_SubmitGPUCommandBuffer(uploadCmdBuf);
	}

	void FTextureBlock::reload(SDL_GPUCopyPass* copyPass) const {
		setup();
		for (int i = 0; i < loadables.size(); ++i) {
			if (loadables[i]) {
				loadables[i]->reload(copyPass);
			}
		}
	}

	void FTextureBlock::resize(int size) const {
		loadables.resize(loadables.size());
		reload();
	}

	void FTextureBlock::setup() const {
		if (texture) {
			sdl::runner::deviceReleaseTexture(texture);
		}
		if (textureTransferBuffer) {
			sdl::runner::deviceReleaseTransferBuffer(textureTransferBuffer);
		}
		texture = sdl::runner::createTextureArray(texW, texH, loadables.size());
		textureTransferBuffer = sdl::runner::deviceCreateTransferBuffer(
			::SDL_GPUTransferBufferUsage::SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
			texW * texH * 4
		);
		sdl::logCritical("Create texture array of size %d", texW * texH * 4);
	}

	// TODO take in any args required by T instead of forcing key
	template <c_ext<FTextureBlock::Item> T, typename... Args> requires std::constructible_from<T, FTextureBlock&, Args&&...>
	T& FTextureBlock::create(Args&&... args) {
		if (freeIndex >= loadables.size()) {
			resize(loadables.size() * 2); // TODO have a better way to resize, watch for failures
		}
		loadables[freeIndex] = make_unique<T>(*this, forward<Args>(args)...);
		T& item = static_cast<T&>(*loadables[freeIndex]);
		freeIndex += 1;
		while (freeIndex < loadables.size() && loadables[freeIndex]) {
			freeIndex += 1;
		}
		return item;
	}
}
