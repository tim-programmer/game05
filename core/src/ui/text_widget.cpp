#include <spdlog/spdlog.h>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnested-anon-types"
#pragma clang diagnostic ignored "-Wgnu-zero-variadic-macro-arguments" 
# include "include/core/SkData.h"
# include "include/core/SkFont.h"
# include "include/core/SkTextBlob.h"
# include "include/core/SkTypeface.h"
# include "include/core/SkFontMgr.h"
# include "include/core/SkFontMetrics.h"
#pragma clang diagnostic pop

#include "resource.h"

#include "text_widget.h"

#ifdef SK_BUILD_FOR_WIN
    #include "include/ports/SkTypeface_win.h"
#elif defined(SK_BUILD_FOR_MAC)
    #include "include/ports/SkFontMgr_mac_ct.h"
#elif defined(SK_BUILD_FOR_UNIX)
    #include "include/ports/SkFontMgr_fontconfig.h"
#endif
#include "include/ports/SkFontScanner_FreeType.h"

namespace {
    sk_sp<SkFontMgr> createFontManager()
    {
#ifdef SK_BUILD_FOR_WIN
        return SkFontMgr_New_DirectWrite();
#elif defined(SK_BUILD_FOR_MAC)
        return SkFontMgr_New_CoreText(nullptr);
#elif defined(SK_BUILD_FOR_UNIX)
        return SkFontMgr_New_FontConfig(nullptr, SkFontScanner_Make_FreeType());
#else
        // Fallback - you might need to implement your own or use a different approach
        return nullptr;
#endif
    }
}

namespace ui {

    text_widget::text_widget(css::element_configuration&& p)
        : widget(std::move(p))
    {
        // std::string font_file1{ "fonts/roboto/Roboto-VariableFont_wdth,wght.ttf" };
        // auto font_data = tr::resource::load_binary(font_file1);

        std::string font_file{ "fonts/casual-dragon/casual-dragon-monospaced.otf" };
        auto font_data = tr::resource::load_binary(font_file);

        auto font_mgr{ createFontManager() };

        sk_sp<SkData> data = SkData::MakeWithCopy(font_data.data(), font_data.size());
        sk_sp<SkTypeface> typeface = font_mgr->makeFromData(data);

        if(typeface) {
            m_font = std::make_unique<SkFont>(typeface, m_font_size);
            // m_font->setTypeface(typeface);
            // m_font->setSize(m_font_size);
            m_font->setEdging(SkFont::Edging::kAntiAlias);

            SkFontMetrics metrics;
            m_line_height = m_font->getMetrics(&metrics);
            m_descent = metrics.fDescent;

            // This is to manually release the reference, after makeFromData() was called as per api docs.
            typeface->unref();
        } else {
            // typeface = SkTypeface:::makeDefault();
            spdlog::critical("Unable to create typeface from font data.");
            throw std::runtime_error("Unable to create typeface from font data.");
        }
    }

    text_widget::~text_widget()
    {

    }
    
    void text_widget::onUpdate(double)
    {
    }

    bool text_widget::onRender(SkCanvas* canvas) const
    {
        const bool changed = widget::onRender(canvas);
        spdlog::debug("onRender text widget");
        
        auto content_bounds = bounds();
        // Calculate how many lines of text we can fit in the bounding rect.
        const int lines_showable = (content_bounds.height() / (m_line_height)) + 1;

        const int start_pos = static_cast<int>(m_text.size()) > lines_showable ? static_cast<int>(m_text.size()) - lines_showable : 0;

        // Start drawing at the bottom of the content area, and work upwards.
        // We use descent to make sure we don't clip the bottom of the text.
        float y = content_bounds.bottom() - m_descent - m_line_height * (lines_showable - 1);

        for(const auto& msg : std::ranges::subrange(m_text.cbegin() + start_pos, m_text.cend())) {
            SkPaint paint;
            paint.setARGB(m_font_color.a, m_font_color.r, m_font_color.g, m_font_color.b);

            canvas->save();
            canvas->clipRect(content_bounds);
            canvas->drawString(msg.c_str(), content_bounds.left(), y, *m_font, paint);
            canvas->restore();

            y += m_line_height;
        }
        return changed;
    }

    bool text_widget::onEvent(const SDL_Event&, bool)
    {
        return false;
    }

    void text_widget::clear()
    {
        m_scroll_pos = 0;
        m_text.clear();
        mark_changed();
    }

    void text_widget::message(std::any param)
    {
        std::string msg;

        if(!param.has_value()) {
            spdlog::critical("text_widget::message with no parameter value.");
            throw std::runtime_error("");
        }

        if(param.type() == typeid(std::string)) {
            msg = std::any_cast<std::string>(param);
        } else if(param.type() == typeid(std::string_view)) {
            msg = std::any_cast<std::string_view>(param);
        } else if(param.type() == typeid(const char*)) {
            msg = std::string{ std::any_cast<const char*>(param) };
        } else if(param.type() == typeid(int)) {
            setMaxLines(static_cast<size_t>(std::any_cast<int>(param)));
        } else if(param.type() == typeid(size_t)) {
            setMaxLines(std::any_cast<size_t>(param));
        }

        if(m_max_lines > 0) {
            if(m_text.size() == m_max_lines) {
                // If we have a max line count, and we're at it, pop the front.
                m_text.pop_front();
            } else if(m_text.size() > m_max_lines) {
                // Just in case, trim excess lines.
                m_text.erase(m_text.begin(), m_text.begin() + (m_text.size() - m_max_lines + 1));
            }
        }

        // not nescessarily an error.
        if(!msg.empty()) {
            m_text.emplace_back(msg);
        }

        spdlog::debug("text count: {}", m_text.size());

        mark_changed();
    }

}