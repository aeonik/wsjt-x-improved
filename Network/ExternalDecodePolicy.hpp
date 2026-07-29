#ifndef EXTERNAL_DECODE_POLICY_HPP__
#define EXTERNAL_DECODE_POLICY_HPP__

#include <QString>
#include <QtGlobal>

namespace ExternalDecodePolicy
{
  inline bool may_adopt_existing_native_row (
    bool canonical_row_exists, bool has_external_history,
    bool has_live_external_record, QString const& current_mode,
    QString const& requested_mode, quint64 current_dial_frequency,
    quint64 requested_dial_frequency)
  {
    return canonical_row_exists
      && !has_external_history
      && !has_live_external_record
      && current_mode == requested_mode
      && current_dial_frequency == requested_dial_frequency;
  }
}

#endif
