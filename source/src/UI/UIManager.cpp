#include "UIManager.h"

#include <ranges>
#include <algorithm>

#include "UIButton.h"
#include "UIDropdown.h"
#include "UIFont.h"
#include "UIImage.h"
#include "UILayoutLoader.h"
#include "UIResource.h"
#include "UIShape.h"
#include "UISlider.h"
#include "UITextField.h"
#include "../Audio/MenuAudio.h"

namespace OpenNFS {
    UILayoutLoader::CallbackRegistry UIManager::SetupDefaultCallbacks() {
        UILayoutLoader::CallbackRegistry callbacks;

        // Register all UI callbacks here
        callbacks["onLogoClick"] = [] { LOG(INFO) << "Clicked onfsLogo"; };
        callbacks["onBackgroundClick"] = [] { LOG(INFO) << "Clicked backgroundGrille"; };

        return callbacks;
    }

    void UIManager::Initialize(std::string const &layoutPath, UILayoutLoader::CallbackRegistry const &callbacks) {
        // Load UI layout from JSON
        LoadLayout(layoutPath, callbacks);
    }

    UIManager::UIManager() {
        Initialize("../resources/ui/menu/layout/raceOverlay.json", SetupDefaultCallbacks());
    }

    UIManager::UIManager(std::string const &layoutPath, UILayoutLoader::CallbackRegistry const &callbacks) {
        Initialize(layoutPath, callbacks);
    }

    UIManager::~UIManager() {
        for (auto const &[key, res] : m_dynamicTextures) {
            if (res.textureID) glDeleteTextures(1, &res.textureID);
        }
        m_dynamicTextures.clear();
    }

    void UIManager::LoadLayout(std::string const &path, UILayoutLoader::CallbackRegistry const &callbacks) {
        m_layoutPath = path;
        m_callbacks = callbacks;
        m_layoutWidth = Config::get().resX;
        m_layoutHeight = Config::get().resY;
        m_uiElements = UILayoutLoader(m_assets->images, m_assets->fonts).LoadLayout(path, callbacks);
        m_focus = -1;
        // Do not carry a held activation into the next screen.
        m_mouseHeld = m_enterHeld = m_escapeHeld = true;
        m_upHeld = m_downHeld = m_leftHeld = m_rightHeld = true;
        m_navRepeatDir = 0;
        m_navRepeatNextTime = 0.0;
    }

    void UIManager::SetText(std::string const &id, std::string const &text) {
        auto element = GetElementWithID(id);
        if (auto field = std::dynamic_pointer_cast<UITextField>(element)) field->text = text;
        if (auto button = std::dynamic_pointer_cast<UIButton>(element)) button->text = text;
        if (auto dropdown = std::dynamic_pointer_cast<UIDropdown>(element)) dropdown->text = text;
    }

    void UIManager::SetOptions(std::string const &id, std::vector<std::string> options, int selected) {
        if (auto dropdown = std::dynamic_pointer_cast<UIDropdown>(GetElementWithID(id)))
            dropdown->SetOptions(std::move(options), selected);
    }

    void UIManager::SetValue(std::string const &id, float value) {
        if (auto slider = std::dynamic_pointer_cast<UISlider>(GetElementWithID(id))) slider->SetValue(value);
    }

    float UIManager::GetValue(std::string const &id) {
        auto slider = std::dynamic_pointer_cast<UISlider>(GetElementWithID(id));
        return slider ? slider->value : 0.f;
    }

    int UIManager::GetSelection(std::string const &id) {
        auto dropdown = std::dynamic_pointer_cast<UIDropdown>(GetElementWithID(id));
        return dropdown ? dropdown->selectedEntry : -1;
    }

    bool UIManager::HasOpenDropdown() const {
        return std::any_of(m_uiElements.begin(), m_uiElements.end(), [](auto const &element) {
            auto dropdown = std::dynamic_pointer_cast<UIDropdown>(element);
            return dropdown && dropdown->visible && dropdown->enabled && dropdown->isOpened;
        });
    }

    void UIManager::SetImage(std::string const &id, std::string const &resource) {
        auto image = std::dynamic_pointer_cast<UIImage>(GetElementWithID(id));
        auto it = m_assets->images.find(resource);
        if (image) {
            image->visible = it != m_assets->images.end();
            if (image->visible) image->resource = it->second;
        }
    }

    void UIManager::SetArchiveImage(std::string const &id, std::string const &archivePath, std::string const &textureName) {
        auto image = std::dynamic_pointer_cast<UIImage>(GetElementWithID(id));
        if (!image) return;
        if (archivePath.empty()) {
            image->visible = false;
            return;
        }
        std::string const cacheKey = archivePath + "#" + textureName;
        auto it = m_dynamicTextures.find(cacheKey);
        if (it == m_dynamicTextures.end()) {
            UIResource loaded = UIResource::LoadFromArchive(archivePath, textureName);
            it = m_dynamicTextures.emplace(cacheKey, loaded).first;
        }
        image->visible = it->second.textureID != 0;
        if (image->visible) image->resource = it->second;
    }

    void UIManager::SetTextureResource(std::string const &id, UIResource const &resource) {
        auto image = std::dynamic_pointer_cast<UIImage>(GetElementWithID(id));
        if (!image) return;
        image->visible = resource.textureID != 0;
        if (image->visible) image->resource = resource;
    }

    void UIManager::SetVisible(std::string const &id, bool visible) {
        if (auto element = GetElementWithID(id)) element->visible = visible;
    }

    void UIManager::SetEnabled(std::string const &id, bool enabled) {
        if (auto element = GetElementWithID(id)) element->enabled = enabled;
    }

    void UIManager::ResizeToWindow() {
        auto *window = glfwGetCurrentContext();
        if (!window) return;
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (width <= 0 || height <= 0 || (width == m_layoutWidth && height == m_layoutHeight)) return;
        Config::get().resX = width;
        Config::get().resY = height;
        glViewport(0, 0, width, height);
        auto oldElements = std::move(m_uiElements);
        int const focus = m_focus;
        // Recompute geometry while retaining selection labels and control state.
        m_uiElements = UILayoutLoader(m_assets->images, m_assets->fonts).LoadLayout(m_layoutPath, m_callbacks);
        m_layoutWidth = width; m_layoutHeight = height;
        m_focus = focus;
        for (auto const &old : oldElements) {
            if (old->id.empty()) continue;
            auto current = GetElementWithID(old->id);
            if (!current || current->type != old->type) continue;
            current->visible = old->visible;
            current->enabled = old->enabled;
            if (auto label = std::dynamic_pointer_cast<UITextField>(old)) SetText(old->id, label->text);
            if (auto button = std::dynamic_pointer_cast<UIButton>(old)) {
                SetText(old->id, button->text);
                std::static_pointer_cast<UIButton>(current)->backgroundColour = button->backgroundColour;
                std::static_pointer_cast<UIButton>(current)->selected = button->selected;
            }
            if (auto image = std::dynamic_pointer_cast<UIImage>(old))
                std::static_pointer_cast<UIImage>(current)->resource = image->resource;
            if (auto shape = std::dynamic_pointer_cast<UIShape>(old))
                std::static_pointer_cast<UIShape>(current)->samples = shape->samples;
            if (auto slider = std::dynamic_pointer_cast<UISlider>(old)) SetValue(old->id, slider->value);
            if (auto dropdown = std::dynamic_pointer_cast<UIDropdown>(old)) {
                auto target = std::static_pointer_cast<UIDropdown>(current);
                target->entries = dropdown->entries;
                target->text = dropdown->text;
                target->selectedEntry = dropdown->selectedEntry;
                target->isVisible = dropdown->isVisible;
            }
        }
    }

    void UIManager::HandleInput(InputManager const &inputManager) {
        ResizeToWindow();
        bool const click = inputManager.mouseLeft && !m_mouseHeld;
        m_mouseHeld = inputManager.mouseLeft;
        auto *window = glfwGetCurrentContext();
        auto pressed = [window](int key) { return window && glfwGetKey(window, key) == GLFW_PRESS; };
        bool const left = pressed(GLFW_KEY_LEFT), right = pressed(GLFW_KEY_RIGHT);
        bool const leftEdge = left && !m_leftHeld, rightEdge = right && !m_rightHeld;
        m_leftHeld = left; m_rightHeld = right;
        bool const up = pressed(GLFW_KEY_UP);
        bool const down = pressed(GLFW_KEY_DOWN) || pressed(GLFW_KEY_TAB);
        bool const enter = pressed(GLFW_KEY_ENTER) || pressed(GLFW_KEY_SPACE);
        bool const escape = inputManager.escape;
        bool upEdge = up && !m_upHeld;
        bool downEdge = down && !m_downHeld;
        bool const enterEdge = enter && !m_enterHeld, escapeEdge = escape && !m_escapeHeld;
        // 长按上下方向键/摇杆防抖连发（首次触发后 320ms 启动，每 115ms 步进 1 格，松手立即停止）
        {
            int const holdDir = up ? -1 : (down ? 1 : 0);
            double const now = glfwGetTime();
            if (holdDir == 0) {
                m_navRepeatDir = 0;
            } else if (holdDir != m_navRepeatDir) {
                m_navRepeatDir = holdDir;
                m_navRepeatNextTime = now + 0.32;
            } else if (now >= m_navRepeatNextTime) {
                if (holdDir < 0) upEdge = true;
                else downEdge = true;
                m_navRepeatNextTime = now + 0.115;
            }
        }
        bool const scrollEdge = inputManager.scrollEvent != m_scrollEvent;
        m_scrollEvent = inputManager.scrollEvent;
        m_upHeld = up; m_downHeld = down; m_enterHeld = enter; m_escapeHeld = escape;
        m_backRequested = false;
        glm::vec2 const cursor{
            inputManager.uiCursorX * Config::get().resX / std::max(1u, Config::get().windowSizeX),
            inputManager.uiCursorY * Config::get().resY / std::max(1u, Config::get().windowSizeY)};
        std::vector<UIElement *> controls;
        UIDropdown *open = nullptr;
        for (auto const &element : m_uiElements) {
            bool control = false;
            if (auto *slider = dynamic_cast<UISlider *>(element.get())) {
                slider->focused = false;
                if (!inputManager.mouseLeft) slider->dragging = false;
                control = true;
            }
            if (auto *button = dynamic_cast<UIButton *>(element.get())) { button->focused = false; control = true; }
            if (auto *dropdown = dynamic_cast<UIDropdown *>(element.get())) {
                dropdown->focused = false;
                dropdown->ConfigurePopup(Config::get().resX, Config::get().resY);
                if (!dropdown->visible || !dropdown->enabled || !dropdown->isVisible) dropdown->isOpened = false;
                if (dropdown->isOpened) open = dropdown;
                control = dropdown->isVisible;
            }
            if (control && element->visible && element->enabled && element->tabOrder >= 0) controls.push_back(element.get());
        }
        std::stable_sort(controls.begin(), controls.end(), [](auto a, auto b) { return a->tabOrder < b->tabOrder; });
        if (!inputManager.mouseLeft) m_popupDragHeld = false;
        if (open && click) m_popupDragHeld = true;
        m_popupCaptured = open != nullptr || m_popupDragHeld;
        if (open) {
            // A cascade owns the whole input event, including an outside click or Escape.
            // Closing it must never activate the control or 3D preview underneath.
            open->focused = true;
            if (escapeEdge) {
                open->isOpened = false;
                MenuAudio::Get().PlayBack();
            } else if (enterEdge) {
                open->Commit();
                MenuAudio::Get().PlayConfirm();
            } else if (upEdge || downEdge || scrollEdge) {
                open->MoveHighlight(upEdge || (scrollEdge && inputManager.scrollDelta > 0) ? -1 : 1);
                MenuAudio::Get().PlayMove();
            } else {
                bool const wasOpen = open->isOpened;
                open->Update(cursor, click);
                if (wasOpen && !open->isOpened && click) MenuAudio::Get().PlayConfirm();
            }
            return;
        }
        m_backRequested = escapeEdge;
        if (escapeEdge) MenuAudio::Get().PlayBack();
        if (!controls.empty()) {
            if (downEdge || upEdge) {
                int const count = static_cast<int>(controls.size());
                int const prevFocus = m_focus;
                m_focus = m_focus < 0 ? (upEdge ? count - 1 : 0) : (m_focus + (upEdge ? count - 1 : 1)) % count;
                if (m_focus != prevFocus) MenuAudio::Get().PlayMove();
            }
            if (m_focus >= static_cast<int>(controls.size())) m_focus = 0;
            if (m_focus >= 0) {
                auto *control = controls[m_focus];
                if (auto *slider = dynamic_cast<UISlider *>(control)) {
                    slider->focused = true;
                    if (leftEdge || rightEdge) {
                        slider->SetValue(slider->value + (rightEdge ? 0.05f : -0.05f), true);
                        MenuAudio::Get().PlayMove();
                    }
                }
                if (auto *button = dynamic_cast<UIButton *>(control)) {
                    button->focused = true;
                    if (enterEdge) {
                        MenuAudio::Get().PlayConfirm();
                        button->Activate();
                    }
                }
                if (auto *dropdown = dynamic_cast<UIDropdown *>(control)) {
                    dropdown->focused = true;
                    if (enterEdge) {
                        MenuAudio::Get().PlayConfirm();
                        dropdown->Open();
                        m_navRepeatDir = 0;
                        m_navRepeatNextTime = glfwGetTime() + 0.35;
                        m_popupCaptured = true;
                        return;
                    }
                }
            }
        }
        bool consumed = false;
        for (auto it = m_uiElements.rbegin(); it != m_uiElements.rend(); ++it) {
            auto const &element = *it;
            if (!element->visible) continue;
            bool hit = false;
            if (auto slider = std::dynamic_pointer_cast<UISlider>(element)) hit = slider->Contains(cursor);
            if (auto button = std::dynamic_pointer_cast<UIButton>(element)) hit = button->Contains(cursor);
            if (auto dropdown = std::dynamic_pointer_cast<UIDropdown>(element)) hit = dropdown->Contains(cursor);
            element->Update(cursor, click && !consumed);
            if (hit && click && !consumed) {
                if (element->enabled) MenuAudio::Get().PlayConfirm();
                auto focused = std::find(controls.begin(), controls.end(), element.get());
                if (focused != controls.end()) m_focus = static_cast<int>(focused - controls.begin());
            }
            consumed |= hit;
        }
        m_popupCaptured = HasOpenDropdown() || m_popupDragHeld;
    }

    void UIManager::Render(uint32_t firstLayer, uint32_t lastLayer) {
        // 自动驱动 1999 原版左上角 16 帧旋转 NFS 徽章 (xs00~xs15)
        if (firstLayer <= 20) {
            if (auto spin = std::dynamic_pointer_cast<UIImage>(GetElementWithID("nfsLogoSpin"))) {
                int const frame = static_cast<int>(glfwGetTime() * 12.0) % 16;
                char key[16];
                std::snprintf(key, sizeof(key), "nfs4Xs%02d", frame);
                auto it = m_assets->images.find(key);
                if (it != m_assets->images.end() && it->second.textureID) {
                    spin->resource = it->second;
                    // 围绕槽位中心 (x=55) 按当前帧真实宽度做 3D 旋转翻牌收缩
                    float const centerX = (spin->location.x + spin->size.x * spin->scale * 0.5f);
                    float const newW = static_cast<float>(it->second.width);
                    spin->location.x = centerX - newW * spin->scale * 0.5f;
                    spin->size.x = newW;
                    spin->size.y = static_cast<float>(it->second.height);
                }
            }
        }
        // UI is composited in painter order and must not inherit the 3D depth buffer.
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        m_uiRenderer.BeginRenderPass();
        if (m_backdropEnabled && lastLayer >= 200 && GetElementWithID("nfs4Bg")) {
            auto itBg = m_assets->images.find("nfs4BgMain");
            if (itBg != m_assets->images.end()) {
                m_uiRenderer.RenderBackdrop(itBg->second);
            }
        }
        for (auto const &element : m_uiElements) {
            if (!element->visible || element->layer < firstLayer || element->layer > lastLayer) continue;
            switch (element->type) {
            case UIElementType::Slider: m_uiRenderer.RenderSlider(static_cast<UISlider *>(element.get())); break;
            case UIElementType::Button: m_uiRenderer.RenderButton(static_cast<UIButton *>(element.get())); break;
            case UIElementType::Dropdown: m_uiRenderer.RenderDropdown(static_cast<UIDropdown *>(element.get())); break;
            case UIElementType::TextField: m_uiRenderer.RenderTextField(static_cast<UITextField *>(element.get())); break;
            case UIElementType::Image: m_uiRenderer.RenderImage(static_cast<UIImage *>(element.get())); break;
            case UIElementType::Shape: m_uiRenderer.RenderShape(static_cast<UIShape *>(element.get())); break;
            }
        }
        // Popups are always composited after their page and 3D preview.
        for (auto const &element : m_uiElements) {
            if (element->visible && element->layer >= firstLayer && element->layer <= lastLayer)
                if (auto dropdown = std::dynamic_pointer_cast<UIDropdown>(element)) m_uiRenderer.RenderDropdownPopup(dropdown.get());
        }
        m_uiRenderer.EndRenderPass();
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
    }

    void UIManager::Update(InputManager const &inputManager) {
        HandleInput(inputManager);
        Render();
    }
    std::shared_ptr<UIElement> UIManager::GetElementWithID(std::string _id) {
        for (auto element : m_uiElements) {
            if (element.get()->id == _id) {
                return element;
            }
        }
        return nullptr;
    }
} // namespace OpenNFS
