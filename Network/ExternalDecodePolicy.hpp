#ifndef EXTERNAL_DECODE_POLICY_HPP__
#define EXTERNAL_DECODE_POLICY_HPP__

#include <QString>
#include <QtGlobal>

namespace ExternalDecodePolicy
{
  inline bool may_adopt_existing_native_row (
    bool canonical_row_exists, bool has_external_history,
    bool has_live_external_record)
  {
    return canonical_row_exists
      && !has_external_history
      && !has_live_external_record;
  }

  inline bool may_restore_operator_mode_preferences (
    bool external_mode_switch)
  {
    return !external_mode_switch;
  }

  inline bool receive_offset_is_valid_for_mode (
    QString const& protocol_mode, quint32 receive_offset)
  {
    auto const minimum = protocol_mode == "MSK144" ? quint32 {1400} : quint32 {200};
    auto const maximum = protocol_mode == "MSK144" ? quint32 {1600} : quint32 {5000};
    return receive_offset >= minimum && receive_offset <= maximum;
  }
}

#endif
