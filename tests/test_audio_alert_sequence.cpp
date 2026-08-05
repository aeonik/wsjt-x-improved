#include <QtTest>

#include "widgets/AudioAlertSequence.hpp"

class TestAudioAlertSequence final : public QObject
{
  Q_OBJECT

private slots:
  void emptySequenceStops ();
  void alertsRetainPriorityAndDelay ();
  void broaderAlertsSuppressNarrowerDuplicates ();
  void resetRestartsPriorityScan ();
};

void TestAudioAlertSequence::emptySequenceStops ()
{
  AudioAlertSequence sequence;
  AudioAlertSequence::Pending pending;

  QVERIFY (!sequence.take_next (pending));
  QVERIFY (!sequence.take_next (pending));
}

void TestAudioAlertSequence::alertsRetainPriorityAndDelay ()
{
  AudioAlertSequence sequence;
  AudioAlertSequence::Pending pending;
  pending.cq = true;
  pending.grid = true;
  pending.my_call = true;

  auto alert = sequence.take_next (pending);
  QCOMPARE (QString {alert.file_name}, QString {"MyCall.wav"});
  QCOMPARE (alert.delay_ms, 1000);

  alert = sequence.take_next (pending);
  QCOMPARE (QString {alert.file_name}, QString {"Grid.wav"});
  QCOMPARE (alert.delay_ms, 1000);

  alert = sequence.take_next (pending);
  QCOMPARE (QString {alert.file_name}, QString {"CQ.wav"});
  QVERIFY (!sequence.take_next (pending));
}

void TestAudioAlertSequence::broaderAlertsSuppressNarrowerDuplicates ()
{
  AudioAlertSequence sequence;
  AudioAlertSequence::Pending pending;
  pending.dxcc = true;
  pending.dxcc_on_band = true;
  pending.continent = true;
  pending.continent_on_band = true;
  pending.grid_on_band = true;
  pending.cq_zone_on_band = true;
  pending.itu_zone_on_band = true;

  auto alert = sequence.take_next (pending);
  QCOMPARE (QString {alert.file_name}, QString {"DXCC.wav"});

  alert = sequence.take_next (pending);
  QCOMPARE (QString {alert.file_name}, QString {"Continent.wav"});
  QVERIFY (!sequence.take_next (pending));
}

void TestAudioAlertSequence::resetRestartsPriorityScan ()
{
  AudioAlertSequence sequence;
  AudioAlertSequence::Pending pending;
  pending.cq = true;

  auto alert = sequence.take_next (pending);
  QCOMPARE (QString {alert.file_name}, QString {"CQ.wav"});

  pending.my_call = true;
  sequence.reset ();
  alert = sequence.take_next (pending);
  QCOMPARE (QString {alert.file_name}, QString {"MyCall.wav"});
}

QTEST_GUILESS_MAIN (TestAudioAlertSequence)

#include "test_audio_alert_sequence.moc"
