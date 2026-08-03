#include <QtTest>

#include "Transceiver/AlcGainController.hpp"

class TestAlcGainController final : public QObject
{
  Q_OBJECT

private slots:
  void requiresTwoHighSamples ();
  void reducesWhileAlcRemainsHigh ();
  void neverRaisesGain ();
  void resetsBetweenTransmissions ();
  void reportsAttenuationLimitOnce ();
  void parsesFlrigYaesuMeterReply ();
  void rejectsInvalidMeterReply ();
};

void TestAlcGainController::requiresTwoHighSamples ()
{
  AlcGainController controller;
  auto result = controller.observe (8, true, 5, 40, 450);
  QCOMPARE (result.action, AlcGainController::Action::None);
  result = controller.observe (8, true, 5, 40, 450);
  QCOMPARE (result.action, AlcGainController::Action::Reduce);
  QCOMPARE (result.attenuation_tenths_db, 50);
}

void TestAlcGainController::reducesWhileAlcRemainsHigh ()
{
  AlcGainController controller;
  controller.observe (10, true, 5, 0, 450);
  auto result = controller.observe (10, true, 5, 0, 450);
  QCOMPARE (result.attenuation_tenths_db, 10);
  result = controller.observe (10, true, 5, 10, 450);
  QCOMPARE (result.action, AlcGainController::Action::Reduce);
  QCOMPARE (result.attenuation_tenths_db, 20);
}

void TestAlcGainController::neverRaisesGain ()
{
  AlcGainController controller;
  controller.observe (10, true, 5, 100, 450);
  controller.observe (10, true, 5, 100, 450);
  auto const result = controller.observe (0, true, 5, 110, 450);
  QCOMPARE (result.action, AlcGainController::Action::None);
  QCOMPARE (result.attenuation_tenths_db, 110);
}

void TestAlcGainController::resetsBetweenTransmissions ()
{
  AlcGainController controller;
  controller.observe (10, true, 5, 0, 450);
  controller.observe (0, false, 5, 0, 450);
  auto const result = controller.observe (10, true, 5, 0, 450);
  QCOMPARE (result.action, AlcGainController::Action::None);
}

void TestAlcGainController::reportsAttenuationLimitOnce ()
{
  AlcGainController controller;
  controller.observe (10, true, 5, 450, 450);
  auto result = controller.observe (10, true, 5, 450, 450);
  QCOMPARE (result.action, AlcGainController::Action::AtLimit);
  result = controller.observe (10, true, 5, 450, 450);
  QCOMPARE (result.action, AlcGainController::Action::None);
}

void TestAlcGainController::parsesFlrigYaesuMeterReply ()
{
  QCOMPARE (parseFlrigYaesuAlcPercent (" 52 4D 34 30 32 36 3B"), 11);
  QCOMPARE (parseFlrigYaesuAlcPercent ("RM4000;"), 0);
  QCOMPARE (parseFlrigYaesuAlcPercent ("RM4255;"), 100);
}

void TestAlcGainController::rejectsInvalidMeterReply ()
{
  QCOMPARE (parseFlrigYaesuAlcPercent ("No response: FTDX3000"), -1);
  QCOMPARE (parseFlrigYaesuAlcPercent ("RM4ABC;"), -1);
  QCOMPARE (parseFlrigYaesuAlcPercent ("RM4999;"), -1);
}

QTEST_GUILESS_MAIN (TestAlcGainController)

#include "test_alc_gain_controller.moc"
