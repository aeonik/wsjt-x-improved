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
};

QTEST_GUILESS_MAIN (TestFt2Mode)

#include "test_ft2_mode.moc"
