#include <QtTest>

#include "widgets/WaterfallUpdatePolicy.hpp"

class TestWaterfallUpdatePolicy final : public QObject
{
  Q_OBJECT

private slots:
  void onlyLiveScrollingRowsChangeHistory ();
};

void TestWaterfallUpdatePolicy::onlyLiveScrollingRowsChangeHistory ()
{
  using WaterfallUpdatePolicy::isLiveRow;

  QVERIFY (isLiveRow (true, false));
  QVERIFY (!isLiveRow (false, false));  // Spectrum-only redraw.
  QVERIFY (!isLiveRow (false, true));   // Saved-history replot.
  QVERIFY (!isLiveRow (true, true));    // Defensive: replots are never live rows.
}

QTEST_GUILESS_MAIN (TestWaterfallUpdatePolicy)

#include "test_waterfall_update_policy.moc"
