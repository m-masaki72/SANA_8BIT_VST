#include "PresetBar.h"

#include "../DSP/FactoryPresets.h"
#include "../PluginProcessor.h"
#include "Console.h"
#include "FlowMap.h"

namespace sana_gui {

namespace {
// E4 の寸法: [1 PRESET 十字キー 液晶] を真ん中に、右に保存・開く
const int KEY_HEIGHT = 30;
const int KEY_TOP = 11;
const int KEY_GAP = 9;
const int GROUP_GAP = 12;
const int BADGE = 14;
const int DPAD = 42;
const int LCD_WIDTH = 300;
const int LCD_HEIGHT = 40;
const int LCD_TOP = 6;

int keyWidth(const TextButton& b) {
  return roundToInt(GlyphArrangement::getStringWidth(shellFont(12.0f), b.getButtonText())) + 24;
}
const int PROBLEM_LINES_MAX = 12;
}  // namespace

PresetBar::PresetBar(PluginProcessor& processor, PresetLibrary library)
    : _processor(processor), _library(std::move(library)) {
  _prev.onClick = [this] { confirmDiscard([this] { stepAndReport(-1); }); };
  _next.onClick = [this] { confirmDiscard([this] { stepAndReport(1); }); };
  _name.onClick = [this] { showMenu(); };
  _save.setButtonText(L("保存", "Save"));
  _open.setButtonText(L("開く", "Open"));
  _save.onClick = [this] { showSaveDialog(); };
  setButtonRole(_save, ButtonRole::Primary);
  setButtonRole(_name, ButtonRole::Cartridge);
  setButtonRole(_prev, ButtonRole::Dpad);
  setButtonRole(_next, ButtonRole::Dpad);
  _open.onClick = [this] { showOpenDialog(); };
  _prev.setTooltip("Previous preset");
  _next.setTooltip("Next preset");
  _save.setTooltip(L("今の音を音色（JSON）として保存します: ", "Save the sound as a preset (JSON) in ") +
                   _library.directory().getFullPathName());
  _open.setTooltip(L("音色（JSON）を開きます", "Open a preset (JSON)"));
  for (auto* c : std::initializer_list<Component*>{&_prev, &_name, &_next, &_save, &_open}) {
    addAndMakeVisible(c);
  }
  refresh();
  startTimerHz(4);
}

PresetBar::~PresetBar() { stopTimer(); }

int PresetBar::currentPosition() const {
  return PresetLibrary::positionOf(_processor.getCurrentProgram(), _processor.getPresetFile(),
                                   FactoryPresets::count(), _library.userPresets());
}

StringArray PresetBar::step(int delta) {
  // 読めない自作ファイルは飛ばして、その向きの次の音色へ
  const auto users = _library.userPresets();
  const int factoryCount = FactoryPresets::count();
  const int total = factoryCount + users.size();
  StringArray skipped;
  int position = currentPosition();
  for (int i = 0; i < total; ++i) {
    position = PresetLibrary::wrap(position + delta, factoryCount, users);
    if (position < factoryCount || !PresetLibrary::read(users[position - factoryCount]).isVoid()) {
      break;
    }
    skipped.add(users[position - factoryCount].getFileName());
  }
  loadPosition(position);
  return skipped;
}

void PresetBar::confirmDiscard(std::function<void()> then) {
  if (!_processor.isModified()) {
    then();
    return;
  }
  AlertWindow::showAsync(
      MessageBoxOptions::makeOptionsOkCancel(
          MessageBoxIconType::QuestionIcon, L("音色", "Preset"),
          L("今の変更は保存されていません。別の音色を読みますか？", "The changes to this sound are not saved. Load another preset?"),
          L("読む", "Load"), L("やめる", "Cancel"), this),
      [safe = Component::SafePointer<PresetBar>(this), next = std::move(then)](int r) {
        if (safe != nullptr && r == 1) {
          next();
        }
      });
}

void PresetBar::stepAndReport(int delta) {
  const auto skipped = step(delta);
  if (!skipped.isEmpty()) {
    showProblems("Preset", "Skipped (not a preset JSON):\n" + skipped.joinIntoString("\n"));
  }
}

String PresetBar::savedName(const String& name) { return name.trim().substring(0, PresetFormat::PRESET_NAME_MAX); }

void PresetBar::loadPosition(int position) {
  const auto users = _library.userPresets();
  const int factoryCount = FactoryPresets::count();
  position = PresetLibrary::wrap(position, factoryCount, users);
  if (position < factoryCount) {
    _processor.loadFactoryPreset(position);
  } else {
    const auto problems = loadUserPreset(users[position - factoryCount]);
    if (problems.isNotEmpty()) {
      showProblems("Preset", problems);
    }
  }
  refresh();
}

String PresetBar::loadUserPreset(const File& file) {
  const auto json = PresetLibrary::read(file);
  if (json.isVoid()) {
    return "Could not read " + file.getFileName() + " (not a preset JSON).";
  }
  const auto result = _processor.applyPreset(json, true, "Load preset");
  _processor.setPresetSource(file.getFileNameWithoutExtension(), file);
  refresh();
  if (result.rejected.isEmpty()) {
    return {};
  }
  auto lines = result.rejected;
  if (lines.size() > PROBLEM_LINES_MAX) {
    lines.removeRange(PROBLEM_LINES_MAX, lines.size());
    lines.add("...");
  }
  return "Some values were skipped:\n" + lines.joinIntoString("\n");
}

File PresetBar::saveAs(const String& name) {
  const auto trimmed = savedName(name);
  const auto file = _library.save(trimmed, _processor.presetJson(trimmed));
  if (file != File()) {
    _processor.setPresetSource(file.getFileNameWithoutExtension(), file);
    _labelKey.clear();  // 同じファイルへの上書きでも、ユーザー音色の数と番号を数え直す
    refresh();
  }
  return file;
}

void PresetBar::refresh() {
  // 保存していない変更があれば名前の後ろに「*」
  const auto name = _processor.getPresetName() + (_processor.isModified() ? " *" : "");
  if (_name.getButtonText() != name) {
    _name.setButtonText(name);
  }
  // カートリッジのラベルの番号は、音色が変わったときだけ数え直す（フォルダを読むので）
  const auto key = String(_processor.getCurrentProgram()) + "|" + _processor.getPresetFile().getFullPathName();
  if (key != _labelKey) {
    _labelKey = key;
    const auto label = cartridgeLabel(_processor.getCurrentProgram(), _processor.getPresetFile(),
                                      FactoryPresets::count(), _library.userPresets());
    _name.getProperties().set(CARTRIDGE_TAG_PROPERTY, label.tag);
    _name.getProperties().set(CARTRIDGE_COUNT_PROPERTY, label.count);
    _name.repaint();
  }
}

PresetBar::CartridgeLabel PresetBar::cartridgeLabel(int program, const File& file, int factoryCount,
                                                    const Array<File>& users) {
  const auto number = [](int n) { return String(n).paddedLeft('0', 2); };
  if (file != File()) {
    const int index = users.indexOf(file);
    // フォルダの外から開いた音色は番号なし
    return index < 0 ? CartridgeLabel{"USER", {}} : CartridgeLabel{"U" + number(index + 1), "/" + String(users.size())};
  }
  return {"P" + number(jlimit(0, jmax(0, factoryCount - 1), program) + 1), "/" + String(factoryCount)};
}

void PresetBar::resized() {
  auto area = getLocalBounds();
  _open.setBounds(area.removeFromRight(keyWidth(_open)).withY(KEY_TOP).withHeight(KEY_HEIGHT));
  area.removeFromRight(KEY_GAP);
  _save.setBounds(area.removeFromRight(keyWidth(_save)).withY(KEY_TOP).withHeight(KEY_HEIGHT));
  area.removeFromRight(GROUP_GAP);
  // 真ん中の組: 札・PRESET・十字キー・液晶（入りきらなければ液晶を縮める）
  const int silkWidth = 42;
  const int fixed = BADGE + GROUP_GAP + silkWidth + GROUP_GAP + DPAD + GROUP_GAP;
  const int lcdWidth = jlimit(120, LCD_WIDTH, area.getWidth() - fixed);
  int x = area.getX() + jmax(0, (area.getWidth() - fixed - lcdWidth) / 2);
  const int centreY = LCD_TOP + LCD_HEIGHT / 2;
  _badge = {x, centreY - BADGE / 2, BADGE, BADGE};
  x += BADGE + GROUP_GAP;
  _silk = {x, centreY - 8, silkWidth, 16};
  x += silkWidth + GROUP_GAP;
  _dpad = {x, centreY - DPAD / 2, DPAD, DPAD};
  const int arm = DPAD / 3;
  _prev.setBounds(_dpad.getX(), _dpad.getY() + arm, arm, arm);
  _next.setBounds(_dpad.getRight() - arm, _dpad.getY() + arm, arm, arm);
  x += DPAD + GROUP_GAP;
  _name.setBounds(x, LCD_TOP, lcdWidth, LCD_HEIGHT);
}

void PresetBar::paint(Graphics& g) {
  console::drawNumberTag(g, _badge.toFloat(), "1", *this);
  console::drawSilk(g, "PRESET", _silk.toFloat(), Justification::centred, *this, 9.5f);
  console::drawDpad(g, _dpad.toFloat(), *this);
}

void PresetBar::showMenu() {
  const auto users = _library.userPresets();
  const int factoryCount = FactoryPresets::count();
  const int current = currentPosition();
  // ファクトリーは用途のフォルダに分ける（番号は並びのまま。フォルダのないものは先頭に）
  PopupMenu factory;
  for (int i = 0; i < factoryCount; ++i) {
    if (FactoryPresets::getCategory(i).isEmpty()) {
      factory.addItem(i + 1, FactoryPresets::getName(i), true, i == current);
    }
  }
  for (const auto& category : FactoryPresets::categories()) {
    PopupMenu folder;
    bool holdsCurrent = false;
    for (int i = 0; i < factoryCount; ++i) {
      if (FactoryPresets::getCategory(i) == category) {
        folder.addItem(i + 1, FactoryPresets::getName(i), true, i == current);
        holdsCurrent = holdsCurrent || i == current;
      }
    }
    factory.addSubMenu(category, folder, true, nullptr, holdsCurrent);
  }
  PopupMenu menu;
  menu.addSubMenu("Factory", factory);
  menu.addSeparator();
  if (users.isEmpty()) {
    menu.addItem(-2, "(no user presets yet)", false);
  }
  for (int i = 0; i < users.size(); ++i) {
    menu.addItem(factoryCount + i + 1, users[i].getFileNameWithoutExtension(), true, factoryCount + i == current);
  }
  menu.addSeparator();
  menu.addItem(-1, "Show preset folder");
  menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&_name),
                     [safe = Component::SafePointer<PresetBar>(this)](int id) {
                       if (safe == nullptr || id == 0) {
                         return;
                       }
                       if (id == -1) {
                         const auto dir = safe->_library.directory();
                         if (dir.createDirectory()) {
                           dir.startAsProcess();
                         }
                         return;
                       }
                       safe->confirmDiscard([safe, position = id - 1] {
                         if (safe != nullptr) {
                           safe->loadPosition(position);
                         }
                       });
                     });
}

void PresetBar::showSaveDialog() {
  _saveWindow = std::make_unique<AlertWindow>(L("音色を保存", "Save preset"), L("音色の名前:", "Name of the preset:"), MessageBoxIconType::NoIcon, this);
  _saveWindow->addTextEditor("name", _processor.getPresetName());
  _saveWindow->addButton(L("保存", "Save"), 1, KeyPress(KeyPress::returnKey));
  _saveWindow->addButton(L("やめる", "Cancel"), 0, KeyPress(KeyPress::escapeKey));
  _saveWindow->enterModalState(true, ModalCallbackFunction::create([safe = Component::SafePointer<PresetBar>(this)](int r) {
                                 if (safe == nullptr || safe->_saveWindow == nullptr) {
                                   return;
                                 }
                                 const auto name = safe->_saveWindow->getTextEditorContents("name").trim();
                                 safe->_saveWindow.reset();
                                 if (r == 1 && name.isNotEmpty()) {
                                   safe->confirmAndSave(name);
                                 }
                               }),
                               false);
}

void PresetBar::confirmAndSave(const String& name) {
  const auto save = [safe = Component::SafePointer<PresetBar>(this), name] {
    if (safe != nullptr && safe->saveAs(name) == File()) {
      safe->showProblems("Save preset", "Could not save to " + safe->_library.directory().getFullPathName());
    }
  };
  // 保存するのと同じ（切り詰めた）名前で、もうあるかを見る
  const auto file = _library.fileFor(savedName(name));
  if (file == File() || !file.existsAsFile()) {
    save();
    return;
  }
  AlertWindow::showAsync(MessageBoxOptions::makeOptionsOkCancel(MessageBoxIconType::QuestionIcon, "Save preset",
                                                         "\"" + file.getFileNameWithoutExtension() +
                                                             "\" already exists. Overwrite it?",
                                                         "Overwrite", "Cancel", this),
                         [save](int r) {
                           if (r == 1) {
                             save();
                           }
                         });
}

void PresetBar::showOpenDialog() {
  const auto dir = _library.directory();
  _chooser = std::make_unique<FileChooser>("Open preset", dir.isDirectory() ? dir : File(), "*.json");
  _chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                        [safe = Component::SafePointer<PresetBar>(this)](const FileChooser& chooser) {
                          if (safe == nullptr || chooser.getResult() == File()) {
                            return;
                          }
                          safe->confirmDiscard([safe, file = chooser.getResult()] {
                            if (safe == nullptr) {
                              return;
                            }
                            const auto problems = safe->loadUserPreset(file);
                            if (problems.isNotEmpty()) {
                              safe->showProblems("Open preset", problems);
                            }
                          });
                        });
}

void PresetBar::showProblems(const String& title, const String& problems) {
  AlertWindow::showAsync(MessageBoxOptions()
                             .withIconType(MessageBoxIconType::WarningIcon)
                             .withTitle(title)
                             .withMessage(problems)
                             .withButton("OK")
                             .withAssociatedComponent(this),
                         nullptr);
}

}  // namespace sana_gui
