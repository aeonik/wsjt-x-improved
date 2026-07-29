#include <QtTest>

#include "Decoder/decodedtext.h"
#include "wsjtx_config.h"

extern "C"
{
  bool stdmsg_ (char const *, fortran_charlen_t)
  {
    return true;
  }
}

class TestDecodedTextSource
  : public QObject
{
  Q_OBJECT

private:
  Q_SLOT void defaultSourceIsUnspecified ()
  {
    DecodedText const decoded {
      "030230   0  0.4 1645 ~  KG7QVK UR3LM KN89"};

    QVERIFY (DecodedText::Source::Unspecified == decoded.source ());
    QVERIFY (decoded.sourceBadge ().isEmpty ());
  }

  Q_SLOT void sourceMetadataDoesNotChangeMessageParsing ()
  {
    QString const line {
      "030230   0  0.4 1645 ~  KG7QVK UR3LM KN89"};
    DecodedText const native {line, DecodedText::Source::WsjtX};
    DecodedText const external {line, DecodedText::Source::External};

    QCOMPARE (native.sourceBadge (), QString {"[W]"});
    QCOMPARE (external.sourceBadge (), QString {"[O]"});
    QCOMPARE (native.string (), external.string ());
    QCOMPARE (native.clean_string (), external.clean_string ());
    QCOMPARE (native.snr (), external.snr ());
    QCOMPARE (native.dt (), external.dt ());
    QCOMPARE (native.frequencyOffset (), external.frequencyOffset ());
    QCOMPARE (native.call (), external.call ());
    QCOMPARE (native.isStandardMessage (), external.isStandardMessage ());

    QString native_call;
    QString native_grid;
    QString external_call;
    QString external_grid;
    native.deCallAndGrid (native_call, native_grid);
    external.deCallAndGrid (external_call, external_grid);
    QCOMPARE (native_call, external_call);
    QCOMPARE (native_grid, external_grid);
  }
};

QTEST_MAIN (TestDecodedTextSource);

#include "test_decodedtext_source.moc"
