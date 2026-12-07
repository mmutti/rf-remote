#include "menu_model.h"

MenuModel::MenuModel(int visible_rows) : visible_rows_(visible_rows > 0 ? visible_rows : 1) {}

void MenuModel::setItems(int count, int selected) {
  count_ = count > 0 ? count : 0;
  if (count_ == 0) {
    selected_ = 0;
    scroll_ = 0;
    return;
  }
  selected_ = selected < 0 ? 0 : (selected >= count_ ? count_ - 1 : selected);
  scroll_ = 0;
  keepVisible();
}

void MenuModel::up() {
  if (count_ == 0) return;
  selected_ = selected_ == 0 ? count_ - 1 : selected_ - 1;
  keepVisible();
}

void MenuModel::down() {
  if (count_ == 0) return;
  selected_ = selected_ == count_ - 1 ? 0 : selected_ + 1;
  keepVisible();
}

void MenuModel::keepVisible() {
  if (selected_ < scroll_) scroll_ = selected_;
  if (selected_ >= scroll_ + visible_rows_) scroll_ = selected_ - visible_rows_ + 1;
}
