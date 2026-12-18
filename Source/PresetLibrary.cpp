#include "PresetLibrary.h"

File PresetLibrary::defaultDirectory() {
  return File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("SANA_8bit_VST").getChildFile("Presets");
}

Array<File> PresetLibrary::userPresets() const {
  auto files = _directory.findChildFiles(File::findFiles, false, "*.json");
  std::sort(files.begin(), files.end(), [](const File& a, const File& b) {
    return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension()) < 0;
  });
  return files;
}

File PresetLibrary::fileFor(const String& name) const {
  const auto fileName = File::createLegalFileName(name.trim()).trim();
  return fileName.isEmpty() ? File() : _directory.getChildFile(fileName + ".json");
}

File PresetLibrary::save(const String& name, const var& json) const {
  const auto file = fileFor(name);
  if (file == File() || !_directory.createDirectory()) {
    return {};
  }
  // replaceWithText は一時ファイルに書いてから置き換える（途中で失敗しても元のファイルは残る）
  return file.replaceWithText(JSON::toString(json) + "\n", false, false, "\n") ? file : File();
}

var PresetLibrary::read(const File& file) {
  if (!file.existsAsFile() || file.getSize() > FILE_SIZE_MAX) {
    return {};
  }
  var json;
  if (JSON::parse(file.loadFileAsString(), json).failed() || json.getDynamicObject() == nullptr) {
    return {};
  }
  return json;
}

int PresetLibrary::positionOf(int factoryIndex, const File& userFile, int factoryCount, const Array<File>& users) {
  if (userFile != File()) {
    const auto index = users.indexOf(userFile);
    if (index >= 0) {
      return factoryCount + index;
    }
  }
  return jlimit(0, jmax(0, factoryCount - 1), factoryIndex);
}

int PresetLibrary::wrap(int position, int factoryCount, const Array<File>& users) {
  const int total = factoryCount + users.size();
  if (total <= 0) {
    return 0;
  }
  return ((position % total) + total) % total;
}
