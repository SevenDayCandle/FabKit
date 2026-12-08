export module fab.Hoverable;

import fab.FUtil;
import fab.FWindow;
import fab.Hitbox;
import std;

namespace fab {
	export class Hoverable : public FWindow::Element {
	public:
		// A "proof-of-life" that VFX can use to check if the Hoverable is still alive before acting on it
		class Token {
		public:
			~Token() {
				if (source) {
					if (source->tokens) {
						std::erase(*source->tokens, this);
					}
					source = nullptr;
				}
			}

			Token(Token&& other) noexcept {
				if (other.source) {
					this->source = other.source;
					if (other.source->tokens) {
						std::ranges::replace(other.source->tokens->begin(), other.source->tokens->end(), &other, this);
					}
					other.source = nullptr;
				}
			}

			Hoverable* operator ->() const { return source; }
			operator bool() const { return source != nullptr; }
			operator Hoverable*() const { return source; }
			operator Hoverable&() const { return *source; }
		private:
			Token(Hoverable* source) : source(source) {}

			Hoverable* source = nullptr;
			friend Hoverable;
		};

		Hoverable(FWindow& window) : Element(window) {}

		Hoverable(Hoverable&& other) noexcept : Element(other.win) {
			if (other.tokens) {
				tokens = move(other.tokens);
				for (Token* token : *tokens) {
					token->source = this;
				}
			}
		}

		~Hoverable() override {
			if (tokens) {
				for (Token* token : *tokens) {
					token->source = nullptr;
				}
			}
		};

		inline virtual bool isHovered() { return getHb()->isHovered(); }
		inline virtual float getBeginX() { return getHb()->x; } // The left-most X coordinate of this object, may be smaller than hb if this has labels
		inline virtual float getBeginY() { return getHb()->y; } // The top-most Y coordinate of this object, may be smaller than hb if this has labels
		inline virtual float getEndX() { return getHb()->x + getHb()->w; } // The right-most X coordinate of this object, may be larger than hb if this has subcomponents
		inline virtual float getEndY() { return getHb()->y + getHb()->h; } // The bottom-most Y coordinate of this object, may be larger than hb if this has subcomponents
		inline virtual Hoverable& setHbExactPos(const float x, const float y) { return getHb()->setRealPos(x, y), *this; }
		inline virtual Hoverable& setHbExactPosX(const float x) { return getHb()->setRealPosX(x), *this; }
		inline virtual Hoverable& setHbExactPosY(const float y) { return getHb()->setRealPosY(y), *this; }
		inline virtual Hoverable& setHbOffsetPos(const float x, const float y) { return getHb()->setOffPos(x, y), *this; }
		inline virtual Hoverable& setHbOffsetPosX(const float x) { return getHb()->setOffPosX(x), *this; }
		inline virtual Hoverable& setHbOffsetPosY(const float y) { return getHb()->setOffPosY(y), *this; }

		Token makeToken();
		void invalidateTokens();

		virtual Hitbox* getHb() = 0;
	private:
		uptr<vec<Token*>> tokens;
	};

	// Generate a token that can be used to track the existence of this hoverable. The token contains a pointer that is nullified when this object is destroyed.
	Hoverable::Token Hoverable::makeToken() {
		Token newToken = Token(this);
		if (!tokens) {
			tokens = make_unique<vec<Token*>>();
		}
		tokens->push_back(&newToken);
		return newToken;
	}

	// Invalidate all tokens doled out by this hoverable and stop tracking them
	void Hoverable::invalidateTokens() {
		if (tokens) {
			for (Token* token : *tokens) {
				token->source = nullptr;
			}
			tokens->clear();
		}
	}
}
