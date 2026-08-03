#ifndef CENTERED_RX_PASSBAND_POLICY_HPP__
#define CENTERED_RX_PASSBAND_POLICY_HPP__

#include <limits>

#include <QtGlobal>

namespace CenteredRxPassbandPolicy
{
  // Bound trusted receiver moves to the local digital-mode passband.  This
  // prevents a stale roster row from turning a receive-focus action into a
  // band change.
  quint64 constexpr maximum_dial_move_hz {10000};

  struct Plan
  {
    quint64 target_frequency {0};
    quint64 rx_dial_frequency {0};
    quint32 rx_df {0};
  };

  inline bool station_is_ready (
    bool rig_online, bool monitoring, bool split_configured,
    bool split_active, quint64 tx_dial_frequency)
  {
    return rig_online && monitoring && split_configured && split_active
      && tx_dial_frequency != 0;
  }

  inline bool make_plan (
    quint64 current_rx_dial, quint64 target_frequency, quint32 requested_rx_df,
    int minimum_rx_df, int maximum_rx_df, Plan * result)
  {
    if (!result || minimum_rx_df < 0 || maximum_rx_df < minimum_rx_df
        || requested_rx_df < static_cast<quint32> (minimum_rx_df)
        || requested_rx_df > static_cast<quint32> (maximum_rx_df)
        || target_frequency < requested_rx_df)
      {
        return false;
      }

    auto const rx_dial = target_frequency - requested_rx_df;
    auto const dial_move = current_rx_dial > rx_dial
      ? current_rx_dial - rx_dial : rx_dial - current_rx_dial;
    if (dial_move > maximum_dial_move_hz)
      {
        return false;
      }

    result->target_frequency = target_frequency;
    result->rx_dial_frequency = rx_dial;
    result->rx_df = requested_rx_df;
    return true;
  }

  inline bool realized_df (
    quint64 target_frequency, quint64 actual_rx_dial,
    int minimum_rx_df, int maximum_rx_df, quint32 * result)
  {
    if (!result || target_frequency < actual_rx_dial) return false;
    auto const difference = target_frequency - actual_rx_dial;
    if (difference > std::numeric_limits<quint32>::max ()
        || difference < static_cast<quint64> (minimum_rx_df)
        || difference > static_cast<quint64> (maximum_rx_df))
      {
        return false;
      }
    *result = static_cast<quint32> (difference);
    return true;
  }
}

#endif
