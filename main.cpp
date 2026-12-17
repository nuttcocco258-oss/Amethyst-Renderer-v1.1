#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include "Shader.hpp"

using namespace geode::prelude;

static float opt(char const* key) {
    return static_cast<float>(Mod::get()->getSettingValue<double>(key));
}

// Nodo que copia lo ya dibujado en pantalla y lo vuelve a pintar con el shader.
// Queda debajo de la interfaz, así que el porcentaje y los botones no se afectan.
class AmethystNode : public CCNode {
    CCGLProgram* m_program = nullptr;
    GLuint m_texture = 0;
    int m_width = 0, m_height = 0;
    float m_time = 0.f;

    bool init() override {
        if (!CCNode::init()) return false;

        m_program = new CCGLProgram();
        if (!m_program->initWithVertexShaderByteArray(VERTEX, FRAGMENT)) return false;
        m_program->addAttribute(kCCAttributeNamePosition, kCCVertexAttrib_Position);
        m_program->addAttribute(kCCAttributeNameTexCoord, kCCVertexAttrib_TexCoords);
        if (!m_program->link()) return false;
        m_program->updateUniforms();

        glGenTextures(1, &m_texture);
        this->scheduleUpdate();
        return true;
    }

    void update(float dt) override { m_time += dt; }

    void set(char const* name, float value) {
        glUniform1f(glGetUniformLocation(m_program->getProgram(), name), value);
    }

    void draw() override {
        auto mod = Mod::get();
        if (!mod->getSettingValue<bool>("enabled")) return;

        GLint vp[4];
        glGetIntegerv(GL_VIEWPORT, vp);
        if (vp[2] <= 0 || vp[3] <= 0) return;

        // Asegura que la textura se use en la unidad 0
        glActiveTexture(GL_TEXTURE0);
        ccGLBindTexture2D(m_texture);
        glBindTexture(GL_TEXTURE_2D, m_texture);
        if (vp[2] != m_width || vp[3] != m_height) {
            m_width = vp[2];
            m_height = vp[3];
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, m_width, m_height, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        while (glGetError() != GL_NO_ERROR) {}
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, vp[0], vp[1], m_width, m_height);

        // Si la copia falla, no dibuja nada: se ve el juego normal en vez de negro
        if (auto error = glGetError(); error != GL_NO_ERROR) {
            static bool logged = false;
            if (!logged) log::error("Amethyst: no se pudo copiar la pantalla (GL {})", error);
            logged = true;
            return;
        }

        m_program->use();

        // Orden: bloom, radio, umbral, rayos, relieve, exposición,
        // contraste, saturación, temperatura, tonemap, tinte, nitidez, croma, viñeta, grano
        static char const* names[15] = {
            "bloom", "bloomRadius", "threshold", "rays", "relief", "exposure",
            "contrast", "saturation", "temperature", "tonemap", "amethyst", "sharpen",
            "chroma", "vignette", "grain"
        };
        static char const* keys[15] = {
            "bloom", "bloom-radius", "bloom-threshold", "rays", "relief", "exposure",
            "contrast", "saturation", "temperature", "tonemap", "amethyst", "sharpen",
            "chroma", "vignette", "grain"
        };
        static float const cristal[15] = {1.1f,1.2f,.6f,.3f,.5f,1.05f,1.1f,1.2f,-.25f,.3f,.45f,.5f,.35f,.25f,0.f};
        static float const cine[15] = {.7f,1.3f,.7f,.6f,.4f,1.f,1.2f,.95f,.2f,.85f,0.f,.2f,.25f,.55f,.25f};
        static float const neon[15] = {2.f,1.5f,.45f,.5f,.15f,1.05f,1.15f,1.5f,-.1f,.25f,.2f,.2f,.6f,.3f,0.f};
        static float const ligero[15] = {.5f,.8f,.7f,0.f,0.f,1.f,1.08f,1.12f,0.f,.2f,0.f,.3f,0.f,.2f,0.f};

        auto preset = mod->getSettingValue<std::string>("preset");
        float const* values = nullptr;
        if (preset == "Cristal") values = cristal;
        else if (preset == "Cine") values = cine;
        else if (preset == "Neon") values = neon;
        else if (preset == "Ligero") values = ligero;

        for (int i = 0; i < 15; i++) set(names[i], values ? values[i] : opt(keys[i]));

        auto samples = static_cast<float>(mod->getSettingValue<int64_t>("samples"));
        set("samples", preset == "Ligero" ? 8.f : samples);
        set("compare", mod->getSettingValue<bool>("compare") ? 1.f : 0.f);
        set("time", m_time);

        auto program = m_program->getProgram();
        glUniform2f(glGetUniformLocation(program, "sun"), opt("sun-x"), opt("sun-y"));
        glUniform2f(glGetUniformLocation(program, "texel"), 1.f / m_width, 1.f / m_height);
        glUniform1i(glGetUniformLocation(program, "screen"), 0);

        static GLfloat const pos[] = {-1,-1, 1,-1, -1,1, 1,1};
        static GLfloat const uv[]  = { 0, 0, 1, 0,  0,1, 1,1};

        ccGLEnableVertexAttribs(kCCVertexAttribFlag_Position | kCCVertexAttribFlag_TexCoords);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glVertexAttribPointer(kCCVertexAttrib_Position, 2, GL_FLOAT, GL_FALSE, 0, pos);
        glVertexAttribPointer(kCCVertexAttrib_TexCoords, 2, GL_FLOAT, GL_FALSE, 0, uv);
        ccGLBlendFunc(GL_ONE, GL_ZERO);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }

public:
    ~AmethystNode() override {
        if (m_texture) ccGLDeleteTexture(m_texture);
        CC_SAFE_RELEASE(m_program);
    }

    static AmethystNode* create() {
        auto node = new AmethystNode();
        if (node->init()) {
            node->autorelease();
            return node;
        }
        delete node;
        return nullptr;
    }
};

class $modify(PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        if (auto node = AmethystNode::create()) {
            node->setID("renderer"_spr);
            bool hasUI = m_uiLayer && m_uiLayer->getParent() == this;
            this->addChild(node, hasUI ? m_uiLayer->getZOrder() - 1 : 1000);
        } else {
            log::error("No se pudo crear el shader de Amethyst");
        }
        return true;
    }
};

class $modify(AmethystPause, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        // Botón pequeño en la esquina inferior izquierda, sin fondo
        auto menu = CCMenu::create();
        menu->setPosition({22.f, 24.f});
        menu->setID("amethyst-menu"_spr);
        this->addChild(menu, 100);

        auto icon = CCSprite::create("crystal.png"_spr);
        if (!icon) return;
        limitNodeSize(icon, {28.f, 30.f}, 1.f, .1f);
        auto button = CCMenuItemSpriteExtra::create(
            icon, this, menu_selector(AmethystPause::onAmethyst)
        );
        button->setID("settings-button"_spr);
        menu->addChild(button);
    }

    void onAmethyst(CCObject*) {
        openSettingsPopup(Mod::get(), false);
    }
};
