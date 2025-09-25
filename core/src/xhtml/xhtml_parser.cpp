#include <ranges>

#include <spdlog/spdlog.h>
#include <gtest/gtest.h>
#include "rapidxml.h"

#include "xhtml_element.h"
#include "xhtml_parser.h"

namespace xhtml {

    void parse_node(document_ptr doc, element* el, const rapidxml::xml_node<>* node)
    {
        if(node != nullptr) {
            std::string node_type_str{ "unknown" };
            if(node->type() == rapidxml::node_type::node_document) {
                node_type_str = "document";
            } else if(node->type() == rapidxml::node_type::node_pi) {
                node_type_str = "pi";
            } else if(node->type() == rapidxml::node_type::node_element) {
                node_type_str = "element";
            } else if(node->type() == rapidxml::node_type::node_data) {
                node_type_str = "data";
            } else if(node->type() == rapidxml::node_type::node_cdata) {
                node_type_str = "cdata";
            } else if(node->type() == rapidxml::node_type::node_comment) {
                node_type_str = "comment";
            } else if(node->type() == rapidxml::node_type::node_declaration) {
                node_type_str = "declaration";
            } else if(node->type() == rapidxml::node_type::node_doctype) {
                node_type_str = "doctype";
            }
            // fmt::println("node({}): '{}' : '{}'", node_type_str, node->name(), node->value());
            // for(rapidxml::xml_attribute<> *attr = node->first_attribute(); 
            //     attr != nullptr; 
            //     attr = attr->next_attribute()) {
            //     fmt::println("  {} = {}", attr->name(), attr->value());
            // }

            if(node->type() == rapidxml::node_type::node_element) {
                auto new_element = std::make_unique<element>(node->name(), node->value());

                attribute_map amap;
                for(rapidxml::xml_attribute<> *attr = node->first_attribute(); 
                    attr != nullptr; 
                    attr = attr->next_attribute()) {
                    attribute new_attr;
                    new_attr.m_name = attr->name();
                    new_attr.m_value = attr->value();
                    new_element->add_attribute(new_attr);
                }
                // recursively parse children
                parse_node(doc, new_element.get(), node->first_node());

                doc->add_element(std::move(new_element));
            } else {
                spdlog::warn("Skipped xhtml element of type {}", node_type_str);
            }

            // parse next sibling
            parse_node(doc, el, node->next_sibling());
        }
    }

    document_ptr parse(std::string_view str)
    {
        if(str.empty()) {
            spdlog::error("Empty xhtml string to parse");
            return {};
        }
        rapidxml::xml_document<> doc;
        std::vector<char> str_data;
        str_data.reserve(str.size());
        str_data.append_range(str);
        str_data.emplace_back(0);
        doc.parse<rapidxml::parse_trim_whitespace/*rapidxml::parse_full*/>(str_data.data());
        rapidxml::xml_node<> *root = doc.first_node();
        auto xhtml_doc = std::make_shared<document>();
        parse_node(xhtml_doc, nullptr, root);
        return xhtml_doc;
    }

}

TEST(xhtml_document_parser, document_parse)
{
    auto docp = xhtml::parse("");
    EXPECT_EQ(docp, nullptr);

    docp = xhtml::parse("<body><div style=\"color:#f00\"><h1/><h2>Heading 2</h2></div></body>");
    EXPECT_NE(docp, nullptr);
    
    docp = xhtml::parse("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE html PUBLIC \"-//W3C//DTD XHTML 1.0 Transitional//EN\" \"DTD/xhtml1-transitional.dtd\">\n"
        "<html xmlns=\"https://www.w3.org/1999/xhtml/\" xml:lang=\"en\" lang=\"en\">\n"
        "<head>\n"
        "    <title>Transitional DTD XHTML</title>\n"
        "</head>\n"
        "<body bgcolor=\"#dae1ed\">\n"
        "    <div style=\"color:#090;font-size:40px;\n"
        "                font-weight:bold;text-align:center;\n"
        "                margin-bottom:-25px;\">Something Witty</div>\n"
        "    <p style=\"text-align:center;font-size:20px;\">\n"
        "        A computer science portal</p>\n"
        "    <p style=\"text-align:center;font-size:20px;\">\n"
        "        Option to choose month:\n"
        "        <select name=\"month\">\n"
        "            <option selected=\"selected\">January</option>\n"
        "            <option>February</option>\n"
        "            <option>March</option>\n"
        "            <option>April</option>\n"
        "            <option>May</option>\n"
        "            <option>June</option>\n"
        "            <option>July</option>\n"
        "            <option>Augusy</option>\n"
        "            <option>September</option>\n"
        "            <option>October</option>\n"
        "            <option>November</option>\n"
        "            <option>December</option>\n"
        "        </select>\n"
        "    </p>\n"
        "</body>\n"
        "</html>\n");

    EXPECT_NE(docp, nullptr);
}
