#include "EditorSettings.h"

namespace sana_gui {

namespace {
const Identifier TAG("SANA_EDITOR");
const Identifier SCALE("scale");
const Identifier THEME("theme");
const Identifier SHOW_SCOPE("showScope");
const Identifier SHOW_KEYBOARD("showKeyboard");
const Identifier AI_SCOPE("aiScope");
const Identifier SHOW_CHARACTER("showCharacter");
const Identifier CHARACTER_VOICE("characterVoice");
}  // namespace

bool EditorSettings::operator==(const EditorSettings& other) const {
  return juce::exactlyEqual(scale, other.scale) && theme == other.theme && showScope == other.showScope &&
         showKeyboard == other.showKeyboard && showCharacter == other.showCharacter &&
         characterVoice == other.characterVoice &&
         aiScope == other.aiScope;
}

std::unique_ptr<XmlElement> EditorSettings::toXml() const {
  auto xml = std::make_unique<XmlElement>(TAG);
  xml->setAttribute(SCALE, (double)scale);
  xml->setAttribute(THEME, themeName(theme));
  xml->setAttribute(SHOW_SCOPE, showScope);
  xml->setAttribute(SHOW_KEYBOARD, showKeyboard);
  xml->setAttribute(AI_SCOPE, aiScope);
  xml->setAttribute(SHOW_CHARACTER, showCharacter);
  xml->setAttribute(CHARACTER_VOICE, characterVoice);
  return xml;
}

EditorSettings EditorSettings::fromXml(const XmlElement* xml) {
  EditorSettings s;
  if (xml == nullptr || !xml->hasTagName(TAG)) {
    return s;
  }
  const auto scale = (float)xml->getDoubleAttribute(SCALE, 1.0);
  s.scale = std::isfinite(scale) ? jlimit(MIN_SCALE, MAX_SCALE, scale) : 1.0f;
  s.theme = themeFromName(xml->getStringAttribute(THEME));
  s.showScope = xml->getBoolAttribute(SHOW_SCOPE, true);
  s.showKeyboard = xml->getBoolAttribute(SHOW_KEYBOARD, true);
  s.showCharacter = xml->getBoolAttribute(SHOW_CHARACTER, true);
  s.characterVoice = xml->getBoolAttribute(CHARACTER_VOICE, true);
  const int scope = xml->getIntAttribute(AI_SCOPE, 15);
  s.aiScope = (scope >= 1 && scope <= 15) ? scope : 15;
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
