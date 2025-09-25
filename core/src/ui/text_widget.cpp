#include <spdlog/spdlog.h>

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

    text_widget::text_widget(const tr::rect& rect, const css::property& p)
        : widget(rect, p)
    {
        // std::string font_file1{ "fonts/roboto/Roboto-VariableFont_wdth,wght.ttf" };
        // auto font_data = tr::resource::load_binary(font_file1);

        std::string font_file{ "fonts/casual-dragon/casual-dragon-monospaced.otf" };
        auto font_data = tr::resource::load_binary(font_file);

        auto font_mgr{ createFontManager() };

        sk_sp<SkData> data = SkData::MakeWithCopy(font_data.data(), font_data.size());
        sk_sp<SkTypeface> typeface = font_mgr->makeFromData(data);

        if(typeface) {
            m_font.setTypeface(typeface);
            m_font.setSize(m_font_size);
            m_font.setEdging(SkFont::Edging::kAntiAlias);

            m_line_height = m_font.getMetrics(nullptr);
            m_x_height = 0;

            // This is to manually release the reference, afteer makeFromData() was called as per api docs.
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
    
    void text_widget::update()
    {
    }

    bool text_widget::render(SkCanvas* canvas) const
    {
        if(is_changed()) {
            spdlog::debug("Render text widget");
            // Calculate how many lines of text we can fit in the bounding rect.
            const int lines_showable = (bounds().height<float>() / (m_x_height + m_line_height)) + 2;

            const int start_pos = static_cast<int>(m_text.size()) > lines_showable ? static_cast<int>(m_text.size()) - lines_showable : 0;

            float y = bounds().bottom<float>();

            for(int n = static_cast<int>(m_text.size()) - 1; n != start_pos; --n) {
                const auto& msg = m_text[n];

                SkPaint paint;
                paint.setARGB(m_font_color.a, m_font_color.r, m_font_color.g, m_font_color.b);

                canvas->save();
                canvas->clipRect(SkRect::MakeLTRB(
                    bounds().x1<float>(),
                    bounds().y1<float>(),
                    bounds().x2<float>(),
                    bounds().y2<float>()
                ));
                canvas->drawString(msg.c_str(), bounds().left<float>(), y, m_font, paint);
                canvas->restore();

                y -= m_x_height + m_line_height;
            }

            mark_changed(false);
            return true;
        }
        return false;
    }

    bool text_widget::handle_event(SDL_Event&, bool)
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
        }

        // not nescessarily an error.
        if(msg.empty()) {
            spdlog::warn("text_widget::message with empty message.");
        }

        m_text.emplace_back(msg);
        mark_changed();
    }

}