module;

#include "SDL3_ttf/SDL_ttf.h"

export module fab.TextDrawable;

import fab.FFont;
import fab.FUtil;
import fab.IDrawable;
import fab.BatchRenderPass;
import sdl.SDLHelpers;
import sdl.SDLRunner;
import std;

// TODO completely redo
/* Represents text to be rendered on the screen */
namespace fab {
	export class TextDrawable : public IDrawable {
	public:
		struct Props {
			FFont& font;
			int wrapW = 0;
			str text = "";
			sdl::Color color = sdl::COLOR_STANDARD;
			sdl::Color colorOutline = sdl::COLOR_BLACK;
		};

		struct SetProps {
			FFont* font = nullptr;
			opt<int> wrapW;
			opt<str> text;
			opt<sdl::Color> color;
			opt<sdl::Color> colorOutline;
		};

		TextDrawable(FFont& font, strv text = "", float w = 0, sdl::Color color = sdl::COLOR_STANDARD, sdl::Color colorOutline = sdl::COLOR_BLACK) : font(&font), wrapW(w), text(text), color(color), colorOutline(colorOutline) {
			TextDrawable::reload();
		}

		TextDrawable(const Props& props) : font(&props.font), wrapW(props.wrapW), text(props.text), color(props.color), colorOutline(props.colorOutline) {
			TextDrawable::reload();
		}

		TextDrawable(const TextDrawable&) = delete;
		TextDrawable(TextDrawable&& other) noexcept : font(other.font), textH(other.textH), textW(other.textW), sequence(std::exchange(other.sequence, nullptr)), textObj(std::exchange(other.textObj, nullptr)), wrapW(other.wrapW), text(move(other.text)), color(move(other.color)), colorOutline(move(other.colorOutline)) {}
		~TextDrawable() override { TextDrawable::dispose(); };

		inline bool empty() const { return text.empty(); }
		inline bool loaded() const { return textObj; }
		inline float getHeight() const override { return textH; }
		inline float getWidth() const override { return textW; }
		inline FFont* getFont() const { return font; }
		inline str::const_iterator getTextBegin() const { return text.begin(); }
		inline str::const_iterator getTextEnd() const { return text.end(); }
		inline size_t getTextLen() const { return text.size(); }
		inline strv getText() const { return text; }

		void dispose() override;
		void reload() const override;
		TextDrawable& set(const SetProps& props);
		TextDrawable& setColor(sdl::Color color);
		TextDrawable& setColorOutline(sdl::Color colorOutline);
		TextDrawable& setFont(FFont& font);
		TextDrawable& setText(strv text);
		TextDrawable& setWrapWidth(float w);
		TextDrawable& textErase(size_t pos, size_t count);
		TextDrawable& textInsert(size_t pos, const char* text);

		void drawCentered(BatchRenderPass& rp, float tX, float tY, float w, float h, float scX, float scY, float rotZ, const sdl::Color* tint, sdl::RenderMode pipeline) override;
	private:
		FFont* font;
		mutable int textH = 0;
		mutable int textW = 0;
		mutable ::TTF_GPUAtlasDrawSequence* sequence = nullptr;
		mutable ::TTF_Text* textObj = nullptr;
		int wrapW = 0;
		str text;
		sdl::Color color = sdl::COLOR_STANDARD;
		sdl::Color colorOutline = sdl::COLOR_BLACK;
	};

	void TextDrawable::dispose() {
		if (textObj) {
			TTF_DestroyText(textObj);
			textObj = nullptr;
			sequence = nullptr;
		}
	}

	void TextDrawable::drawCentered(BatchRenderPass& rp, float tX, float tY, float w, float h, float scX, float scY, float rotZ, const sdl::Color* tint, sdl::RenderMode pipeline) {
		if (textW <= 0 || textH <= 0) {
			return;
		}

		float glyphScaleX = scX * w / textW;
		float glyphScaleY = scY * h / textH;

		rp.setPipeline(sdl::runner::pipelineForMode(pipeline));

		// TODO account for shadows
		for (::TTF_GPUAtlasDrawSequence* cur = sequence; cur != nullptr; cur = cur->next) {
			rp.setTexture(cur->atlas_texture);
			sdl::Point* uv = cur->uv;
			sdl::Point* xy = cur->xy;

			/* Each quad has four vertices, going top-left, top-right, bottom-right, bottom-left. 
			 * While the Y coordinate in FabKit goes from top to bottom, the Y coordinate system from TTF_GPUAtlasDrawSequence goes from bottom to top.
			 * However, the V coordinate in both FabKit and TTF_GPUAtlasDrawSequence goes from bottom to top.
			*/
			for (int i = 0; i < cur->num_vertices; i += 4) {
				int br = i + 2;
				float cX = 0.5 * (glyphScaleX * (xy[i].x + xy[br].x) - glyphScaleX * textW);
				float cY = 0.5 * (-glyphScaleY * (xy[i].y + xy[br].y) - glyphScaleY * textH);

				float finalTX, finalTY;
				if (rotZ != 0) {
					float cosZ = std::cos(rotZ);
					float sinZ = std::sin(rotZ);

					finalTX = tX + cX * cosZ + cY * cosZ;
					finalTY = tY - cX * sinZ + cY * sinZ;
				}
				else {
					finalTX = tX + cX;
					finalTY = tY + cY;
				}

				rp.pushVertexData({
					.transform = BatchRenderPass::makeTransform(finalTX, finalTY, glyphScaleX * (xy[br].x - xy[i].x), glyphScaleY * (xy[br].y - xy[i].y), rotZ),
					.color = *tint,
					.coord = BatchRenderPass::makeCoord(uv[i].x, uv[i].y, uv[br].x, uv[br].y),
					.texInd = 0,
				});
			}
		}
	}

	void TextDrawable::reload() const {
		if (textObj) {
			TTF_DestroyText(textObj);
		}
		textObj = font->createText(text);
		if (TTF_SetTextWrapWidth(textObj, wrapW)) {
			sequence = TTF_GetGPUTextDrawData(textObj);
			if (!TTF_GetTextSize(textObj, &textW, &textH)) {
				sdl::logError("Failed to read text: %s", sdl::getError());
				textH = textW = 0;
			}
		}
		else {
			sequence = nullptr;
		}
	}

	TextDrawable& TextDrawable::set(const SetProps& props) {
		if (props.text.has_value()) {
			this->text = props.text.value();
		}
		if (props.color.has_value()) {
			this->color = props.color.value();
		}
		if (props.colorOutline.has_value()) {
			this->colorOutline = props.colorOutline.value();
		}
		if (props.wrapW.has_value()) {
			this->wrapW = props.wrapW.value();
		}
		if (props.font) {
			this->font = props.font;
		}
		return *this;
	}

	TextDrawable& TextDrawable::setColor(sdl::Color color) {
		this->color = color;
		return *this;
	}

	TextDrawable& TextDrawable::setColorOutline(sdl::Color colorOutline) {
		this->colorOutline = colorOutline;
		return *this;
	}

	TextDrawable& TextDrawable::setFont(FFont& font) {
		this->font = &font;
		return *this;
	}

	TextDrawable& TextDrawable::setText(strv text) {
		this->text = text;
		return *this;
	}

	TextDrawable& TextDrawable::setWrapWidth(float w) {
		wrapW = w;
		return *this;
	}

	TextDrawable& TextDrawable::textErase(size_t pos, size_t count) {
		text.erase(pos, count);
		return *this;
	}

	TextDrawable& TextDrawable::textInsert(size_t pos, const char* add) {
		text.insert(pos, add);
		return *this;
	}
}
