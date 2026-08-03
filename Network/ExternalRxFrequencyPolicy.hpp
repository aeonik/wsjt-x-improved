#ifndef EXTERNAL_RX_FREQUENCY_POLICY_HPP__
#define EXTERNAL_RX_FREQUENCY_POLICY_HPP__

#include <QString>
#include <QtGlobal>

namespace ExternalRxFrequencyPolicy
{
  inline bool context_matches (
    quint64 current_dial, QString const& current_mode,
    quint64 expected_dial, QString const& expected_mode)
  {
    return current_dial == expected_dial && current_mode == expected_mode;
  }

  inline bool station_is_safe (
    bool transmitting, bool tuning, bool tx_pending, bool ptt)
  {
    return !transmitting && !tuning && !tx_pending && !ptt;
  }

  inline bool offset_is_in_range (
    quint32 requested_offset, int minimum_offset, int maximum_offset)
  {
    return minimum_offset >= 0
      && maximum_offset >= minimum_offset
      && requested_offset >= static_cast<quint32> (minimum_offset)
      && requested_offset <= static_cast<quint32> (maximum_offset);
  }
}

#endif
