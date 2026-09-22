#include <algorithm>

#include <QtTest>
#include <QByteArray>
#include <QDataStream>

#include "helper_functions.h"
#include "models/Bands.hpp"
#include "models/FrequencyList.hpp"
#include "models/Modes.hpp"

class TestFt2Mode final : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void modeRegistrationRoundTrips ()
  {
    // Existing profiles serialize these numeric values.  Adding FT2 must not
    // reinterpret saved FST4, FST4W, or Q65 frequency records.
    QCOMPARE (static_cast<int> (Modes::FST4), 10);
    QCOMPARE (static_cast<int> (Modes::FST4W), 11);
    QCOMPARE (static_cast<int> (Modes::Q65), 12);
    QCOMPARE (static_cast<int> (Modes::FT2), 13);

    QCOMPARE (Modes::value (QStringLiteral ("FT2")), Modes::FT2);
    QCOMPARE (QString::fromLatin1 (Modes::name (Modes::FT2)),
              QStringLiteral ("FT2"));

    QByteArray encoded;
    {
      QDataStream out {&encoded, QIODevice::WriteOnly};
      out << Modes::FT2;
    }
    Modes::Mode decoded {Modes::ALL};
    {
      QDataStream in {&encoded, QIODevice::ReadOnly};
      in >> decoded;
    }
    QCOMPARE (decoded, Modes::FT2);
  }

  void autoCqReplyMatchesTheCallerQueueModes ()
  {
    QVERIFY (Modes::auto_cq_reply (Modes::FT8));
    QVERIFY (Modes::auto_cq_reply (Modes::FT4));
    QVERIFY (Modes::auto_cq_reply (Modes::FT2));
    QVERIFY (Modes::auto_cq_reply (Modes::FST4));
    QVERIFY (Modes::auto_cq_reply (Modes::Q65));
    QVERIFY (Modes::auto_cq_reply (Modes::MSK144));
    QVERIFY (Modes::auto_cq_reply (Modes::JT65));
    QVERIFY (Modes::auto_cq_reply (Modes::JT9));
    QVERIFY (!Modes::auto_cq_reply (Modes::WSPR));
    QVERIFY (!Modes::auto_cq_reply (Modes::FST4W));
    QVERIFY (!Modes::auto_cq_reply (Modes::JT4));
    QVERIFY (!Modes::auto_cq_reply (Modes::Echo));
    QVERIFY (!Modes::auto_cq_reply (Modes::FreqCal));

    QCOMPARE (QString::fromLatin1 (Modes::decode_marker (Modes::FT2)),
              QStringLiteral ("*"));
    QCOMPARE (QString::fromLatin1 (Modes::decode_marker (Modes::FT4)),
              QStringLiteral ("+"));
    QCOMPARE (QString::fromLatin1 (Modes::decode_marker (Modes::FT8)),
              QStringLiteral ("~"));
    QVERIFY (Modes::decode_marker (Modes::WSPR) == nullptr);
  }

  void transmitWindowMatchesFt2Frame ()
  {
    // 105 symbols at 288 samples/symbol plus the normal 0.5 s guard.
    QVERIFY (qAbs (tx_duration (QStringLiteral ("FT2"), 3.75, 3456, false)
                   - 3.02) < 1.e-12);
  }

  void provisionalWorkingFrequenciesAreInstalled ()
  {
    Bands bands;
    FrequencyList_v2_101 frequencies {&bands};
    frequencies.reset_to_defaults ();

    QList<quint64> actual;
    for (auto const& item : frequencies.frequency_list ())
      {
        if (Modes::FT2 == item.mode_)
          {
            actual.append (item.frequency_);
            QVERIFY (item.preferred_);
          }
      }
    std::sort (actual.begin (), actual.end ());

    QList<quint64> expected {
      1843000, 3578000, 5357000, 7052000, 10144000, 14084000,
      18108000, 21144000, 24923000, 28184000, 50320000, 144177000
    };
    QCOMPARE (actual, expected);
  }

  void missingSavedFt2RowsUseSameBandDefault ()
  {
    Bands bands;
    FrequencyList_v2_101 frequencies {&bands};

    // Reproduce a profile saved before FT2 existed: filtering the saved
    // table cannot select a row, but the compiled defaults remain available.
    frequencies.frequency_list (FrequencyList_v2_101::FrequencyItems {});
    frequencies.filter (IARURegions::R2, Modes::FT2, true);
    QCOMPARE (frequencies.rowCount (), 0);
    QCOMPARE (frequencies.best_working_frequency (14074000), -1);
    QCOMPARE (frequencies.default_working_frequency (
                14074000, IARURegions::R2, Modes::FT2), quint64 {14084000});
    QCOMPARE (frequencies.default_working_frequency (
                7074000, IARURegions::R2, Modes::FT2), quint64 {7052000});
    QCOMPARE (frequencies.default_working_frequency (
                12345, IARURegions::R2, Modes::FT2), quint64 {0});
  }
};

QTEST_GUILESS_MAIN (TestFt2Mode)

#include "test_ft2_mode.moc"
