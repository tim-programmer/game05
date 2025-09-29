#include <map>

#include <spdlog/spdlog.h>

#include "css_property_color.h"

namespace css {

    bool convert_hex_digit(char d, int& value) noexcept
    {
        if(d >= 'A' && d <= 'F') {
            value = d - 'A' + 10;
        } else if(d >= 'a' && d <= 'f') {
            value = d - 'a' + 10;
        } else if(d >= '0' && d <= '9') {
            value = d - '0';
        } else {
            return false;
        }
        return true;
    }

    bool css_color::set_hash(std::string_view hash) noexcept
    {
        std::string s{ hash };
        if(s.empty()) {
            return false;
        }
        if(s[0] == '#') {
            s = s.substr(1);
        }

        if(s.length() == 3 || s.length() == 4) {
            int r_hex = 0, g_hex = 0, b_hex = 0, a_hex = 15;
            if(s.length() == 4) {
                if(!convert_hex_digit(s[3], a_hex)) {
                    return false;
                }
            }
            if(convert_hex_digit(s[0], r_hex) && convert_hex_digit(s[1], g_hex) && convert_hex_digit(s[2], b_hex)) {
                set_rgba_u8((r_hex << 4) | r_hex, (g_hex << 4) | g_hex, (b_hex << 4) | b_hex, (a_hex << 4) | a_hex);
                return true;
            }
            return false;
        }

        if(s.length() == 6 || s.length() == 8) {
            int rh_hex = 0, rl_hex = 0, gh_hex = 0, gl_hex = 0, bh_hex = 0, bl_hex = 0;
            if(convert_hex_digit(s[0], rh_hex) && convert_hex_digit(s[1], rl_hex)
                && convert_hex_digit(s[2], gh_hex) && convert_hex_digit(s[3], gl_hex)
                && convert_hex_digit(s[4], bh_hex) && convert_hex_digit(s[5], bl_hex)) {
                    int ah_hex = 0xf, al_hex = 0xf;
                    if(s.length() == 8) {
                        if(!convert_hex_digit(s[6], ah_hex) || !convert_hex_digit(s[7], al_hex)) {
                            return false;
                        }
                    }
                    set_rgba_u8((rh_hex << 4) | rl_hex, (gh_hex << 4) | gl_hex, (bh_hex << 4) | bl_hex, (ah_hex << 4) | al_hex);
                    return true;
            }
        }
        return false;
    }

    std::string css_color::to_string()
    {
        if(m_use_current_color) {
            return "currentColor";
        }
        return fmt::format("#{:02x}{:02x}{:02x}{:02x}", 
            static_cast<uint8_t>(m_rgba[0] * 255),
            static_cast<uint8_t>(m_rgba[1] * 255),
            static_cast<uint8_t>(m_rgba[2] * 255),
            static_cast<uint8_t>(m_rgba[3] * 255)
        );
    }

    bool get_color_from_name(const std::string& name, css_color& c)
    {
        static std::map<std::string, css_color> m_color_name_table;
        if(m_color_name_table.empty()) {
            // https://drafts.csswg.org/css-css_color-4/#named-colors
            // from note -- kek
            // "these css_color names are standardized here, not because they are good, but 
            // because their use and implementation has been widespread for decades and 
            // the standard needs to reflect reality."
            m_color_name_table["aliceblue"] = css_color(240, 248, 255);			// #f0f8ff
            m_color_name_table["antiquewhite"] = css_color(250, 235, 215);		// #faebd7
            m_color_name_table["aqua"] = css_color(0, 255, 255);				// #00ffff
            m_color_name_table["aquamarine"] = css_color(127, 255, 212);		// #7fffd4
            m_color_name_table["azure"] = css_color(240, 255, 255);				// #f0ffff
            m_color_name_table["beige"] = css_color(245, 245, 220);				// #f5f5dc
            m_color_name_table["bisque"] = css_color(255, 228, 196);			// #ffe4c4
            m_color_name_table["black"] = css_color(0, 0, 0);					// #000000
            m_color_name_table["blanchedalmond"] = css_color(255, 235, 205);	// #ffebcd
            m_color_name_table["blue"] = css_color(0, 0, 255);					// #0000ff
            m_color_name_table["blueviolet"] = css_color(138, 43, 226);			// #8a2be2
            m_color_name_table["brown"] = css_color(165, 42, 42);				// #a52a2a
            m_color_name_table["burlywood"] = css_color(222, 184, 135);			// #deb887
            m_color_name_table["cadetblue"] = css_color(95, 158, 160);			// #5f9ea0
            m_color_name_table["chartreuse"] = css_color(127, 255, 0);			// #7fff00
            m_color_name_table["chocolate"] = css_color(210, 105, 30);			// #d2691e
            m_color_name_table["coral"] = css_color(255, 127, 80);				// #ff7f50
            m_color_name_table["cornflowerblue"] = css_color(100, 149, 237);	// #6495ed
            m_color_name_table["cornsilk"] = css_color(255, 248, 220);			// #fff8dc
            m_color_name_table["crimson"] = css_color(220, 20, 60);				// #dc143c
            m_color_name_table["cyan"] = css_color(0, 255, 255);				// #00ffff
            m_color_name_table["darkblue"] = css_color(0, 0, 139);				// #00008b
            m_color_name_table["darkcyan"] = css_color(0, 139, 139);			// #008b8b
            m_color_name_table["darkgoldenrod"] = css_color(184, 134, 11);		// #b8860b
            m_color_name_table["darkgray"] = css_color(169, 169, 169);			// #a9a9a9
            m_color_name_table["darkgreen"] = css_color(0, 100, 0);				// #006400
            m_color_name_table["darkgrey"] = css_color(169, 169, 169);			// #a9a9a9
            m_color_name_table["darkkhaki"] = css_color(189, 183, 107);			// #bdb76b
            m_color_name_table["darkmagenta"] = css_color(139, 0, 139);			// #8b008b
            m_color_name_table["darkolivegreen"] = css_color(85, 107, 47);		// #556b2f
            m_color_name_table["darkorange"] = css_color(255, 140, 0);			// #ff8c00
            m_color_name_table["darkorchid"] = css_color(153, 50, 204);			// #9932cc
            m_color_name_table["darkred"] = css_color(139, 0, 0);				// #8b0000
            m_color_name_table["darksalmon"] = css_color(233, 150, 122);		// #e9967a
            m_color_name_table["darkseagreen"] = css_color(143, 188, 143);		// #8fbc8f
            m_color_name_table["darkslateblue"] = css_color(72, 61, 139);		// #483d8b
            m_color_name_table["darkslategray"] = css_color(47, 79, 79);		// #2f4f4f
            m_color_name_table["darkslategrey"] = css_color(47, 79, 79);		// #2f4f4f
            m_color_name_table["darkturquoise"] = css_color(0, 206, 209);		// #00ced1
            m_color_name_table["darkviolet"] = css_color(148, 0, 211);          // #9400d3
            m_color_name_table["deeppink"] = css_color(255, 20, 147);			// #ff1493
            m_color_name_table["deepskyblue"] = css_color(0, 191, 255);			// #00bfff
            m_color_name_table["dimgray"] = css_color(105, 105, 105);			// #696969
            m_color_name_table["dimgrey"] = css_color(105, 105, 105);			// #696969
            m_color_name_table["dodgerblue"] = css_color(30, 144, 255);			// #1e90ff
            m_color_name_table["firebrick"] = css_color(178, 34, 34);			// #b22222
            m_color_name_table["floralwhite"] = css_color(255, 250, 240);		// #fffaf0
            m_color_name_table["forestgreen"] = css_color(34, 139, 34);			// #228b22
            m_color_name_table["fuchsia"] = css_color(255, 0, 255);				// #ff00ff
            m_color_name_table["gainsboro"] = css_color(220, 220, 220);			// #dcdcdc
            m_color_name_table["ghostwhite"] = css_color(248, 248, 255);		// #f8f8ff
            m_color_name_table["gold"] = css_color(255, 215, 0);				// #ffd700
            m_color_name_table["goldenrod"] = css_color(218, 165, 32);			// #daa520
            m_color_name_table["gray"] = css_color(128, 128, 128);				// #808080
            m_color_name_table["green"] = css_color(0, 128, 0);					// #008000
            m_color_name_table["greenyellow"] = css_color(173, 255, 47);		// #adff2f
            m_color_name_table["grey"] = css_color(128, 128, 128);				// #808080
            m_color_name_table["honeydew"] = css_color(240, 255, 240);			// #f0fff0
            m_color_name_table["hotpink"] = css_color(255, 105, 180);			// #ff69b4
            m_color_name_table["indianred"] = css_color(205, 92, 92);			// #cd5c5c
            m_color_name_table["indigo"] = css_color(75, 0, 130);				// #4b0082
            m_color_name_table["ivory"] = css_color(255, 255, 240);				// #fffff0
            m_color_name_table["khaki"] = css_color(240, 230, 140);				// #f0e68c
            m_color_name_table["lavender"] = css_color(230, 230, 250);			// #e6e6fa
            m_color_name_table["lavenderblush"] = css_color(255, 240, 245);		// #fff0f5
            m_color_name_table["lawngreen"] = css_color(124, 252, 0);			// #7cfc00
            m_color_name_table["lemonchiffon"] = css_color(255, 250, 205);		// #fffacd
            m_color_name_table["lightblue"] = css_color(173, 216, 230);			// #add8e6
            m_color_name_table["lightcoral"] = css_color(240, 128, 128);		// #f08080
            m_color_name_table["lightcyan"] = css_color(224, 255, 255);			// #e0ffff
            m_color_name_table["lightgoldenrodyellow"] = css_color(250, 250, 210);// #fafad2
            m_color_name_table["lightgray"] = css_color(211, 211, 211);			// #d3d3d3
            m_color_name_table["lightgreen"] = css_color(144, 238, 144);		// #90ee90
            m_color_name_table["lightgrey"] = css_color(211, 211, 211);			// #d3d3d3
            m_color_name_table["lightpink"] = css_color(255, 182, 193);			// #ffb6c1
            m_color_name_table["lightsalmon"] = css_color(255, 160, 122);		// #ffa07a
            m_color_name_table["lightseagreen"] = css_color(32, 178, 170);		// #20b2aa
            m_color_name_table["lightskyblue"] = css_color(135, 206, 250);		// #87cefa
            m_color_name_table["lightslategray"] = css_color(119, 136, 153);	// #778899
            m_color_name_table["lightslategrey"] = css_color(119, 136, 153);	// #778899
            m_color_name_table["lightsteelblue"] = css_color(176, 196, 222);	// #b0c4de
            m_color_name_table["lightyellow"] = css_color(255, 255, 224);		// #ffffe0
            m_color_name_table["lime"] = css_color(0, 255, 0);					// #00ff00
            m_color_name_table["limegreen"] = css_color(50, 205, 50);			// #32cd32
            m_color_name_table["linen"] = css_color(250, 240, 230);				// #faf0e6
            m_color_name_table["magenta"] = css_color(255, 0, 255);				// #ff00ff
            m_color_name_table["maroon"] = css_color(128, 0, 0);				// #800000
            m_color_name_table["mediumaquamarine"] = css_color(102, 205, 170);	// #66cdaa
            m_color_name_table["mediumblue"] = css_color(0, 0, 205);			// #0000cd
            m_color_name_table["mediumorchid"] = css_color(186, 85, 211);		// #ba55d3
            m_color_name_table["mediumpurple"] = css_color(147, 112, 219);		// #9370db
            m_color_name_table["mediumseagreen"] = css_color(60, 179, 113);		// #3cb371
            m_color_name_table["mediumslateblue"] = css_color(123, 104, 238);	// #7b68ee
            m_color_name_table["mediumspringgreen"] = css_color(0, 250, 154);	// #00fa9a
            m_color_name_table["mediumturquoise"] = css_color(72, 209, 204);	// #48d1cc
            m_color_name_table["mediumvioletred"] = css_color(199, 21, 133);	// #c71585
            m_color_name_table["midnightblue"] = css_color(25, 25, 112);		// #191970
            m_color_name_table["mintcream"] = css_color(245, 255, 250);			// #f5fffa
            m_color_name_table["mistyrose"] = css_color(255, 228, 225);			// #ffe4e1
            m_color_name_table["moccasin"] = css_color(255, 228, 181);			// #ffe4b5
            m_color_name_table["navajowhite"] = css_color(255, 222, 173);		// #ffdead
            m_color_name_table["navy"] = css_color(0, 0, 128);					// #000080
            m_color_name_table["oldlace"] = css_color(253, 245, 230);			// #fdf5e6
            m_color_name_table["olive"] = css_color(128, 128, 0);				// #808000
            m_color_name_table["olivedrab"] = css_color(107, 142, 35);			// #6b8e23
            m_color_name_table["orange"] = css_color(255, 165, 0);				// #ffa500
            m_color_name_table["orangered"] = css_color(255, 69, 0);			// #ff4500
            m_color_name_table["orchid"] = css_color(218, 112, 214);			// #da70d6
            m_color_name_table["palegoldenrod"] = css_color(238, 232, 170);		// #eee8aa
            m_color_name_table["palegreen"] = css_color(152, 251, 152);			// #98fb98
            m_color_name_table["paleturquoise"] = css_color(175, 238, 238);		// #afeeee
            m_color_name_table["palevioletred"] = css_color(219, 112, 147);		// #db7093
            m_color_name_table["papayawhip"] = css_color(255, 239, 213);		// #ffefd5
            m_color_name_table["peachpuff"] = css_color(255, 218, 185);			// #ffdab9
            m_color_name_table["peru"] = css_color(205, 133, 63);				// #cd853f
            m_color_name_table["pink"] = css_color(255, 192, 203);				// #ffc0cb
            m_color_name_table["plum"] = css_color(221, 160, 221);				// #dda0dd
            m_color_name_table["powderblue"] = css_color(176, 224, 230);		// #b0e0e6
            m_color_name_table["purple"] = css_color(128, 0, 128);				// #800080
            m_color_name_table["rebeccapurple"] = css_color(102, 51, 153);		// #663399
            m_color_name_table["red"] = css_color(255, 0, 0);					// #ff0000
            m_color_name_table["rosybrown"] = css_color(188, 143, 143);			// #bc8f8f
            m_color_name_table["royalblue"] = css_color(65, 105, 225);			// #4169e1
            m_color_name_table["saddlebrown"] = css_color(139, 69, 19);			// #8b4513
            m_color_name_table["salmon"] = css_color(250, 128, 114);			// #fa8072
            m_color_name_table["sandybrown"] = css_color(244, 164, 96);			// #f4a460
            m_color_name_table["seagreen"] = css_color(46, 139, 87);			// #2e8b57
            m_color_name_table["seashell"] = css_color(255, 245, 238);			// #fff5ee
            m_color_name_table["sienna"] = css_color(160, 82, 45);				// #a0522d
            m_color_name_table["silver"] = css_color(192, 192, 192);			// #c0c0c0
            m_color_name_table["skyblue"] = css_color(135, 206, 235);			// #87ceeb
            m_color_name_table["slateblue"] = css_color(106, 90, 205);			// #6a5acd
            m_color_name_table["slategray"] = css_color(112, 128, 144);			// #708090
            m_color_name_table["slategrey"] = css_color(112, 128, 144);			// #708090
            m_color_name_table["snow"] = css_color(255, 250, 250);				// #fffafa
            m_color_name_table["springgreen"] = css_color(0, 255, 127);			// #00ff7f
            m_color_name_table["steelblue"] = css_color(70, 130, 180);			// #4682b4
            m_color_name_table["tan"] = css_color(210, 180, 140);				// #d2b48c
            m_color_name_table["teal"] = css_color(0, 128, 128);				// #008080
            m_color_name_table["thistle"] = css_color(216, 191, 216);			// #d8bfd8
            m_color_name_table["tomato"] = css_color(255, 99, 71);				// #ff6347
            m_color_name_table["turquoise"] = css_color(64, 224, 208);			// #40e0d0
            m_color_name_table["violet"] = css_color(238, 130, 238);			// #ee82ee
            m_color_name_table["wheat"] = css_color(245, 222, 179);				// #f5deb3
            m_color_name_table["white"] = css_color(255, 255, 255);				// #ffffff
            m_color_name_table["whitesmoke"] = css_color(245, 245, 245);		// #f5f5f5
            m_color_name_table["yellow"] = css_color(255, 255, 0);				// #ffff00
            m_color_name_table["yellowgreen"] = css_color(154, 205, 50);		// #9acd32 
        }
        auto it = m_color_name_table.find(name);
        if(it == m_color_name_table.cend()) {
            return false;
        }
        c = it->second;
        return true;
    }

    bool get_system_color_from_name(const std::string& name, css_color& c)
    {
        static std::map<std::string, css_color> m_system_color_name_table;
        if(m_system_color_name_table.empty()) {
            // We don't get actual system colors we just use some reasonable defaults.
            m_system_color_name_table["AccentColor"] = css_color(178, 153, 236);        // Background of accented user interface controls. 
            m_system_color_name_table["AccentColorText"] = css_color(0, 0, 0);          // Text of accented user interface controls. 
            m_system_color_name_table["ActiveText"] = css_color(238, 0, 0);             // Text in active links. For light backgrounds, traditionally red. 
            m_system_color_name_table["ButtonBorder"] = css_color(143, 143, 157);       // The base border css_color for push buttons. 
            m_system_color_name_table["ButtonFace"] = css_color(233, 233, 237);         // The face background css_color for push buttons. 
            m_system_color_name_table["ButtonText"] = css_color(0, 0, 0);               // Text on push buttons. 
            m_system_color_name_table["Canvas"] = css_color(255, 255, 255);             // Background of application content or documents. 
            m_system_color_name_table["CanvasText"] = css_color(0, 0, 0);               // Text in application content or documents. 
            m_system_color_name_table["Field"] = css_color(255, 255, 255);              // Background of input fields. 
            m_system_color_name_table["FieldText"] = css_color(0, 0, 0);                // Text in input fields. 
            m_system_color_name_table["GrayText"] = css_color(109, 109, 109);           // Disabled text. (Often, but not necessarily, gray.) 
            m_system_color_name_table["Highlight"] = css_color(178, 153, 236);          // Background of selected text, for example from ::selection. 
            m_system_color_name_table["HighlightText"] = css_color(0, 0, 0);            // Text of selected text. 
            m_system_color_name_table["LinkText"] = css_color(0, 0, 238);               // Text in non-active, non-visited links. For light backgrounds, traditionally blue. 
            m_system_color_name_table["Mark"] = css_color(255, 255, 0);                 // Background of text that has been specially marked (such as by the HTML mark element). 
            m_system_color_name_table["MarkText"] = css_color(0, 0, 0);                 // Text that has been specially marked (such as by the HTML mark element). 
            m_system_color_name_table["SelectedItem"] = css_color(178, 153, 236);       // Background of selected items, for example a selected checkbox. 
            m_system_color_name_table["SelectedItemText"] = css_color(0, 0, 0);         // Text of selected items. 
            m_system_color_name_table["VisitedText"] = css_color(85, 26, 139);          // Text in visited links. For light backgrounds, traditionally purple. 
        }
        auto it = m_system_color_name_table.find(name);
        if(it == m_system_color_name_table.cend()) {
            return false;
        }
        c = it->second;
        return true;
    }

    bool css_color::get_color_by_name(std::string_view name, css_color& c)
    {
        return get_color_from_name(std::string{ name }, c);
    }

    bool css_color::get_color_by_system_name(std::string_view name, css_color& c)
    {
        return get_system_color_from_name(std::string{ name }, c);
    }

    uint32_t css_color::as_rgba_uint32() const noexcept
    {
        uint32_t rgba = 0;
        for(size_t n = 0; n != 4; ++n) {
            rgba <<= 8;
            rgba |= std::clamp<uint32_t>(std::round(m_rgba[n] * 255.0f), 0, 255);
        }
        return rgba;
    }
}
