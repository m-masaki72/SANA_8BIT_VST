#include "EditorSettings.h"

namespace sana_gui {

namespace {
const Identifier TAG("SANA_EDITOR");
const Identifier SCALE("scale");
const Identifier SHOW_KEYBOARD("showKeyboard");
const Identifier AI_ALL("aiAll");
const Identifier CHARACTER_VOICE("characterVoice");
const Identifier CLICK_SOUND("clickSound");
const Identifier THEME("theme");
}  // namespace

bool EditorSettings::operator==(const EditorSettings& other) const {
  return juce::exactlyEqual(scale, other.scale) && showKeyboard == other.showKeyboard &&
         characterVoice == other.characterVoice && clickSound == other.clickSound && aiAll == other.aiAll &&
         theme == other.theme;
}

std::unique_ptr<XmlElement> EditorSettings::toXml() const {
  auto xml = std::make_unique<XmlElement>(TAG);
  xml->setAttribute(SCALE, (double)scale);
  xml->setAttribute(SHOW_KEYBOARD, showKeyboard);
  xml->setAttribute(AI_ALL, aiAll);
  xml->setAttribute(CHARACTER_VOICE, characterVoice);
  xml->setAttribute(CLICK_SOUND, clickSound);
  xml->setAttribute(THEME, themeName(theme));
  return xml;
}

EditorSettings EditorSettings::fromXml(const XmlElement* xml) {
  EditorSettings s;
  if (xml == nullptr || !xml->hasTagName(TAG)) {
    return s;
  }
  const auto scale = (float)xml->getDoubleAttribute(SCALE, 1.0);
  s.scale = std::isfinite(scale) ? jlimit(MIN_SCALE, MAX_SCALE, scale) : 1.0f;
  s.showKeyboard = xml->getBoolAttribute(SHOW_KEYBOARD, true);
  s.characterVoice = xml->getBoolAttribute(CHARACTER_VOICE, true);
  s.clickSound = xml->getBoolAttribute(CLICK_SOUND, true);
  s.aiAll = xml->getBoolAttribute(AI_ALL, true);
  // 前の版の値（昔のテーマの名前）や知らない名前は既定のテーマ
  const auto theme = themeFromName(xml->getStringAttribute(THEME));
  s.theme = isConsoleTheme(theme) ? theme : DEFAULT_THEME;
  return s;
}

File EditorSettings::defaultFile() {
  return File::getSpecialLocation(File::userApplicationDataDirectory)
      .getChildFile("SANA_8bit_VST")
      .getChildFile("editor.xml");
}

EditorSettings EditorSettings::load(const File& file) {
  if (!file.existsAsFile()) {
    return {};
  }
  const auto xml = XmlDocument::parse(file);
  return fromXml(xml.get());
}

bool EditorSettings::save(const File& file) const {
  if (!file.getParentDirectory().createDirectory()) {
    return false;
  }
  // XmlElement::writeTo は TemporaryFile に書いてから置き換える
  return toXml()->writeTo(file);
}

}  // namespace sana_gui
