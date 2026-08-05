#include <QtTest>

#include "widgets/LogQsoAutomation.hpp"

class TestLogQsoAutomation final : public QObject
{
  Q_OBJECT

private slots:
  void ordinaryQsoHonorsAutoLog ();
  void ordinaryQsoPromptsWhenAutoLogIsOff ();
  void houndQsoHonorsAutoLog ();
  void foxQsoRemainsAutomatic ();
};

void TestLogQsoAutomation::ordinaryQsoHonorsAutoLog ()
{
  QVERIFY (LogQsoAutomation::accept_without_prompt (true, false));
}

void TestLogQsoAutomation::ordinaryQsoPromptsWhenAutoLogIsOff ()
{
  QVERIFY (!LogQsoAutomation::accept_without_prompt (false, false));
}

void TestLogQsoAutomation::houndQsoHonorsAutoLog ()
{
  QVERIFY (LogQsoAutomation::accept_without_prompt (true, false));
  QVERIFY (!LogQsoAutomation::accept_without_prompt (false, false));
}

void TestLogQsoAutomation::foxQsoRemainsAutomatic ()
{
  QVERIFY (LogQsoAutomation::accept_without_prompt (false, true));
  QVERIFY (LogQsoAutomation::accept_without_prompt (true, true));
}

QTEST_GUILESS_MAIN (TestLogQsoAutomation)

#include "test_log_qso_automation.moc"
