#include <QtTest>

#include "Transceiver/SplitFrequencyPolicy.hpp"

class TestSplitFrequencyPolicy final
  : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void sameFrequencySplitLocksTransmitVfoToReceiveVfo ()
  {
    auto const plan = SplitFrequencyPolicy::make_plan (
      14095600, 14074000, -1000, 12, -7, true);

    QCOMPARE (plan.xit_, qint64 {0});
    QCOMPARE (plan.nominal_tx_frequency_, quint64 {14095600});
    QCOMPARE (plan.rig_tx_frequency_, quint64 {14095612});
  }

  void ordinarySplitRetainsIndependentTransmitPlan ()
  {
    auto const plan = SplitFrequencyPolicy::make_plan (
      14095600, 14074000, -1000, 12, -7, false);

    QCOMPARE (plan.xit_, qint64 {-1000});
    QCOMPARE (plan.nominal_tx_frequency_, quint64 {14073000});
    QCOMPARE (plan.rig_tx_frequency_, quint64 {14072993});
  }
};

QTEST_GUILESS_MAIN (TestSplitFrequencyPolicy)

#include "test_split_frequency_policy.moc"
