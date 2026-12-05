#include "victron_button.h"
#include "../victron.h"

namespace esphome::victron {

// Always written: commands such as NvmSave repeat the same value
void HexButton::press_action() {
  this->parent_->write_register(this->register_, this->type_, this->value_, this->nvm_, true);
}

}  // namespace esphome::victron
