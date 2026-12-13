// SPDX-License-Identifier: GPL-3.0-or-later
// T-018 (T-017 review): InPlaceListModel::updateRowsInPlace, shared by GridModel and RecentShelfModel: removed,
// moved, inserted and changed rows instead of a reset (views keep scroll position and focus), refused above half of
// the rows replaced; checked with QAbstractItemModelTester after every step.
#include "ui/InPlaceListModel.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QtTest>

namespace {

struct Row
{
    QString key;
    int value = 0;
    friend bool operator==(const Row &, const Row &) = default;
};

class RowModel : public InPlaceListModel
{
public:
    using InPlaceListModel::InPlaceListModel;

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override
    {
        return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
    }

    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override
    {
        if (!checkIndex(index, CheckIndexOption::IndexIsValid) || role != Qt::DisplayRole) {
            return {};
        }
        const Row &row = m_rows.at(index.row());
        return QStringLiteral("%1=%2").arg(row.key).arg(row.value);
    }

    // true: updated in place; false: refused (the test resets).
    bool update(const QList<Row> &next)
    {
        if (updateRowsInPlace(m_rows, next, [](const Row &row) { return row.key; })) {
            return true;
        }
        beginResetModel();
        m_rows = next;
        endResetModel();
        return false;
    }

    [[nodiscard]] const QList<Row> &rows() const { return m_rows; }

private:
    QList<Row> m_rows;
};

QList<Row> rows(std::initializer_list<const char *> keys)
{
    QList<Row> result;
    for (const char *key : keys) {
        result.append({QString::fromLatin1(key), 0});
    }
    return result;
}

} // namespace

class TestInPlaceListModel : public QObject
{
    Q_OBJECT

private slots:
    void firstFillResets()
    {
        RowModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QVERIFY(!model.update(rows({"a", "b"})));
        QCOMPARE(model.rows(), rows({"a", "b"}));
        // Same rows: nothing happens.
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        QVERIFY(model.update(rows({"a", "b"})));
        QCOMPARE(changed.size(), 0);
        // Empty to empty: in place (nothing to do).
        RowModel empty;
        QVERIFY(empty.update({}));
    }

    void changedRowsEmitDataChanged()
    {
        RowModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        (void)model.update(rows({"a", "b", "c"}));
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
        QList<Row> next = rows({"a", "b", "c"});
        next[1].value = 7;
        QVERIFY(model.update(next));
        QCOMPARE(reset.size(), 0);
        QCOMPARE(changed.size(), 1);
        QCOMPARE(changed.constFirst().at(0).toModelIndex().row(), 1);
        QCOMPARE(model.rows(), next);
    }

    void insertMoveRemove_data()
    {
        QTest::addColumn<QList<Row>>("before");
        QTest::addColumn<QList<Row>>("after");
        QTest::addColumn<int>("inserted");
        QTest::addColumn<int>("removed");
        QTest::addColumn<int>("moved");

        QTest::newRow("new in front") << rows({"a", "b", "c"}) << rows({"n", "a", "b", "c"}) << 1 << 0 << 0;
        QTest::newRow("new at the end") << rows({"a", "b", "c"}) << rows({"a", "b", "c", "n"}) << 1 << 0 << 0;
        QTest::newRow("oldest leaves") << rows({"a", "b", "c"}) << rows({"a", "b"}) << 0 << 1 << 0;
        QTest::newRow("shelf shift") << rows({"a", "b", "c", "d"}) << rows({"n", "a", "b", "c"}) << 1 << 1 << 0;
        QTest::newRow("last to front") << rows({"a", "b", "c"}) << rows({"c", "a", "b"}) << 0 << 0 << 1;
        QTest::newRow("swap") << rows({"a", "b", "c", "d"}) << rows({"a", "c", "b", "d"}) << 0 << 0 << 1;
        QTest::newRow("reverse") << rows({"a", "b", "c", "d"}) << rows({"d", "c", "b", "a"}) << 0 << 0 << 3;
        QTest::newRow("mixed") << rows({"a", "b", "c", "d", "e", "f"}) << rows({"f", "a", "x", "c", "d", "e"}) << 1 << 1
                               << 1;
    }

    void insertMoveRemove()
    {
        QFETCH(QList<Row>, before);
        QFETCH(QList<Row>, after);
        RowModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        (void)model.update(before);
        QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
        QSignalSpy inserted(&model, &QAbstractItemModel::rowsInserted);
        QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
        QSignalSpy moved(&model, &QAbstractItemModel::rowsMoved);
        QVERIFY(model.update(after));
        QCOMPARE(reset.size(), 0);
        QCOMPARE(model.rows(), after);
        QTEST(static_cast<int>(inserted.size()), "inserted");
        QTEST(static_cast<int>(removed.size()), "removed");
        QTEST(static_cast<int>(moved.size()), "moved");
    }

    void largeChangesAreRefused()
    {
        RowModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        (void)model.update(rows({"a", "b", "c", "d"}));
        QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
        // Two of four replaced (2 removed + 2 inserted > half of 4): refused.
        QVERIFY(!model.update(rows({"a", "b", "x", "y"})));
        QCOMPARE(reset.size(), 1);
        // One of four replaced (1 removed + 1 inserted, not above half of 4): in place.
        QVERIFY(model.update(rows({"a", "b", "x", "z"})));
        QCOMPARE(reset.size(), 1);
        QCOMPARE(model.rows(), rows({"a", "b", "x", "z"}));
        // Everything gone: refused (reset to empty).
        QVERIFY(!model.update({}));
        QCOMPARE(model.rowCount(), 0);
    }
};

QTEST_GUILESS_MAIN(TestInPlaceListModel)
#include "tst_in_place_list_model.moc"
