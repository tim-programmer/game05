#include <spdlog/spdlog.h>

#include "resource.h"

#include "text_widget.h"

namespace UI {

    text_widget::text_widget(const tr::rect& rect, std::any)
        : widget(rect)
    {
        std::string font_file{ "fonts/roboto/Roboto-VariableFont_wdth,wght.ttf" };
        auto font_data = tr::resource::load_binary(font_file);
        // if(tvg::Text::load("Roboto", reinterpret_cast<const char*>(font_data.data()), font_data.size(), "ttf", true) != tvg::Result::Success) {
        //     spdlog::critical("Unable to load font file '{}'.", font_file);
        //     std::exit(1);
        // }

        // // Estimate the height of a line of text
        // auto text = tvg::Text::gen();
        // text->font("Roboto");
        // text->size(m_font_size);
        // text->text("XXXXXXXXXXX");
        // float bbx, bby, bbw, bbh;
        // text->bounds(&bbx, &bby, &bbw, &bbh);

        // Rough calculate the height of one line of text.
        m_line_height = m_font_size / 2.0f;
        // m_x_height = bbh;
    }

    text_widget::~text_widget()
    {

    }
    
    void text_widget::update()
    {
    }

    bool text_widget::render(SkCanvas* ) const
    {
        if(is_changed()) {
            // Calculate how many lines of text we can fit in the bounding rect.
            const int lines_showable = (bounds().height<float>() / (m_x_height + m_line_height)) + 1;

            const int start_pos = static_cast<int>(m_text.size()) > lines_showable ? static_cast<int>(m_text.size()) - lines_showable : 0;

            // float y = bounds().bottom<float>();

            for(int n = static_cast<int>(m_text.size()) - 1; n != start_pos; --n) {
                // const auto& msg = m_text[n];

                // auto text = tvg::Text::gen();
                // text->font("Roboto");
                // // Set left/bottom as alignment.
                // text->align( 0.0f, 1.0f);

                // text->layout(10.0f /* bounds().width<float>() */, 0);
                // text->translate(bounds().left<float>(), y);
                // text->size(m_font_size);
                // text->text(msg.c_str());
                // text->fill(m_font_color.r, m_font_color.g, m_font_color.b);
                // // text->bounds
                // canvas->push(text);

                // y -= m_x_height + m_line_height;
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
            std::exit(1);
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