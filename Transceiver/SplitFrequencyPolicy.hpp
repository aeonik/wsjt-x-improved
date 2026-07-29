#ifndef SPLIT_FREQUENCY_POLICY_HPP__
#define SPLIT_FREQUENCY_POLICY_HPP__

#include <QtGlobal>

namespace SplitFrequencyPolicy
{
  struct Plan
  {
    qint64 xit_;
    quint64 nominal_tx_frequency_;
    quint64 rig_tx_frequency_;
  };

  inline Plan make_plan (
    quint64 receive_nominal_frequency, quint64 split_base_frequency,
    qint64 requested_xit, qint64 receive_correction,
    qint64 transmit_correction, bool same_frequency_required)
  {
    auto const xit = same_frequency_required ? qint64 {0} : requested_xit;
    auto const nominal_tx_frequency = static_cast<qint64> (
      same_frequency_required
        ? receive_nominal_frequency
        : split_base_frequency) + xit;
    auto const rig_tx_frequency = nominal_tx_frequency
      + (same_frequency_required ? receive_correction : transmit_correction);
    return {
      xit,
      static_cast<quint64> (nominal_tx_frequency),
      static_cast<quint64> (rig_tx_frequency)
    };
  }
}

#endif
