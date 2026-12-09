// The texture browser: opens when the texture name under the wheel is clicked. A night-glass panel over the
// editor with a search field and a scrolling list of every texture, grouped by category (or by biome).
// Click a row to load it; Esc / click outside closes; Enter loads the first match.
#pragma once
#include "PluginProcessor.h"
#include "Theme.h"

class TextureBrowser : public juce::Component, private juce::TextEditor::Listener {
public:
    explicit TextureBrowser(TexturizerProcessor&);
    ~TextureBrowser() override;
    void open(std::vector<TextureInfo>, juce::Rectangle<float> panel);
    void close();
    bool isOpen() const { return isVisible(); }
    void setSearch(const juce::String& s) { search.setText(s, juce::sendNotification); }
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    struct Row { int idx = -1; bool header = false; juce::String title; int biome = 0; int count = 0; };
    class List : public juce::Component {
    public:
        explicit List(TextureBrowser& b) : owner(b) {}
        void paint(juce::Graphics&) override;
        void mouseMove(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseUp(const juce::MouseEvent&) override;
        TextureBrowser& owner; int hover = -1;
    };
    void rebuild();
    void pick(int textureIdx);
    void textEditorTextChanged(juce::TextEditor&) override { rebuild(); }
    void textEditorReturnKeyPressed(juce::TextEditor&) override;
    void textEditorEscapeKeyPressed(juce::TextEditor&) override { close(); }
    int selectedIndex() const;

    static constexpr int headerH = 34, rowH = 30;
    TexturizerProcessor& proc;
    std::vector<TextureInfo> infos;
    std::vector<Row> rows;
    juce::Rectangle<float> panel;
    juce::TextEditor search;
    juce::Viewport view;
    List list { *this };
    bool byFolder = true;   // default: group by category
    juce::Rectangle<float> tabBiome, tabFolder;
};
