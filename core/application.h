#include <string>

namespace core {

    struct application_info {
        virtual ~application_info() {}
        std::string m_name{ "core application" };
        int m_width{ 1920 };
        int m_height{ 1080 };
    };

    class application {
    public:
        application(const application_info& info = {});
        virtual ~application();

        void initialize();
        bool update(float t);
        void render();
        void terminate();
    private:
        application_info m_info;
    };

}
