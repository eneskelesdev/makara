// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-018): InPlaceListModel::updateRowsInPlace under random edit rounds. Every round applies a random mix of
// inserts, removals, moves and value changes, then checks with QAbstractItemModelTester (fatal on any inconsistency)
// that the model ends with exactly the target rows, that a refusal leaves the rows untouched, that a persistent index
// of a kept row follows the row, and that the in-place / reset decision matches the 50 % rule.
#include "ui/InPlaceListModel.h"

#include <QAbstractItemModelTester>
#include <QPersistentModelIndex>
#include <QRandomGenerator>
#include <QSignalSpy>
#include <QtTest>

using namespace Qt::StringLiterals;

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
        if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
            return {};
        }
        const Row &row = m_rows.at(index.row());
        if (role == Qt::DisplayRole) {
            return row.key;
        }
        if (role == Qt::UserRole) {
            return row.value;
        }
        return {};
    }

    // Returns {inPlace, rowsBeforeIfRefused}.
    bool update(const QList<Row> &next, QList<Row> *untouchedOnRefusal = nullptr)
    {
        const QList<Row> before = m_rows;
        if (updateRowsInPlace(m_rows, next, [](const Row &row) { return row.key; })) {
            return true;
        }
        if (untouchedOnRefusal != nullptr) {
            *untouchedOnRefusal = m_rows;
        }
        Q_ASSERT(m_rows == before);
        beginResetModel();
        m_rows = next;
        endResetModel();
        return false;
    }

    [[nodiscard]] const QList<Row> &rows() const { return m_rows; }

private:
    QList<Row> m_rows;
};

// Model contents read back through the model API (what a view sees).
QList<Row> viewRows(const QAbstractItemModel &model)
{
    QList<Row> result;
    for (int row = 0; row < model.rowCount(); ++row) {
        const QModelIndex index = model.index(row, 0);
        result.append({model.data(index, Qt::DisplayRole).toString(), model.data(index, Qt::UserRole).toInt()});
    }
    return result;
}

} // namespace

class TestInPlaceListModelQa : public QObject
{
    Q_OBJECT

private slots:
    void randomRounds_data()
    {
        QTest::addColumn<quint32>("seed");
        QTest::addColumn<int>("startSize");
        QTest::addColumn<int>("maxEdits");
        for (quint32 seed : {1U, 7U, 42U, 1234U, 98765U}) {
            QTest::addRow("small seed %u", seed) << seed << 5 << 2;
            QTest::addRow("medium seed %u", seed) << seed << 30 << 6;
            QTest::addRow("large seed %u", seed) << seed << 200 << 40;
        }
    }

    void randomRounds()
    {
        QFETCH(quint32, seed);
        QFETCH(int, startSize);
        QFETCH(int, maxEdits);
        QRandomGenerator random(seed);
        int nextKey = 0;
        auto freshRow = [&] { return Row{u"k%1"_s.arg(nextKey++), static_cast<int>(random.bounded(1000))}; };

        RowModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        QList<Row> current;
        for (int i = 0; i < startSize; ++i) {
            current.append(freshRow());
        }
        (void)model.update(current);
        QCOMPARE(model.rows(), current);

        int inPlaceRounds = 0;
        int refusedRounds = 0;
        for (int round = 0; round < 300; ++round) {
            QList<Row> next = model.rows();
            const int edits = 1 + static_cast<int>(random.bounded(maxEdits));
            for (int e = 0; e < edits; ++e) {
                const int op = static_cast<int>(random.bounded(4));
                if (op == 0) { // insert
                    next.insert(static_cast<int>(random.bounded(static_cast<int>(next.size()) + 1)), freshRow());
                } else if (op == 1 && !next.isEmpty()) { // remove
                    next.removeAt(static_cast<int>(random.bounded(static_cast<int>(next.size()))));
                } else if (op == 2 && next.size() > 1) { // move
                    const int from = static_cast<int>(random.bounded(static_cast<int>(next.size())));
                    const int to = static_cast<int>(random.bounded(static_cast<int>(next.size())));
                    next.move(from, to);
                } else if (!next.isEmpty()) { // change value
                    next[static_cast<int>(random.bounded(static_cast<int>(next.size())))].value =
                        static_cast<int>(random.bounded(1000));
                }
            }
            // Never leave the list empty for long (keeps the rounds meaningful).
            if (next.isEmpty()) {
                next.append(freshRow());
            }

            // Expected decision (50 % rule, counted on keys).
            QSet<QString> oldKeys;
            for (const Row &row : model.rows()) {
                oldKeys.insert(row.key);
            }
            QSet<QString> newKeys;
            for (const Row &row : next) {
                newKeys.insert(row.key);
            }
            const qsizetype removed = (oldKeys - newKeys).size();
            const qsizetype inserted = (newKeys - oldKeys).size();
            const qsizetype largest = qMax(next.size(), model.rows().size());
            const bool expectInPlace = largest == 0 || static_cast<double>(removed + inserted) <= 0.5 * largest;

            // A persistent index on a row that stays must follow it.
            QPersistentModelIndex tracked;
            QString trackedKey;
            for (int row = 0; row < model.rowCount(); ++row) {
                if (newKeys.contains(model.rows().at(row).key)) {
                    tracked = model.index(row, 0);
                    trackedKey = model.rows().at(row).key;
                    break;
                }
            }

            QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
            QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
            const QList<Row> before = model.rows();
            const bool inPlace = model.update(next);
            QCOMPARE(inPlace, expectInPlace);
            QCOMPARE(model.rows(), next);
            QCOMPARE(viewRows(model), next);
            if (inPlace) {
                ++inPlaceRounds;
                QCOMPARE(reset.size(), 0);
                if (!trackedKey.isEmpty()) {
                    QVERIFY2(tracked.isValid(), "a kept row lost its persistent index");
                    QCOMPARE(tracked.data(Qt::DisplayRole).toString(), trackedKey);
                }
                // dataChanged only for rows whose value really changed.
                for (const QList<QVariant> &args : std::as_const(changed)) {
                    const int row = args.at(0).toModelIndex().row();
                    const QString key = model.rows().at(row).key;
                    const auto old = std::ranges::find(before, key, &Row::key);
                    QVERIFY2(old == before.cend() || old->value != model.rows().at(row).value,
                             "dataChanged for an unchanged row");
                }
            } else {
                ++refusedRounds;
                QCOMPARE(reset.size(), 1);
            }
        }
        qInfo() << "in place" << inPlaceRounds << "refused" << refusedRounds;
        QVERIFY(inPlaceRounds > 0);
    }

    // Unchanged rows produce no signals at all.
    void identicalUpdateIsSilent()
    {
        RowModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        QList<Row> rows;
        for (int i = 0; i < 50; ++i) {
            rows.append({u"k%1"_s.arg(i), i});
        }
        (void)model.update(rows);
        QSignalSpy any(&model, &QAbstractItemModel::layoutChanged);
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        QSignalSpy inserted(&model, &QAbstractItemModel::rowsInserted);
        QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
        QSignalSpy moved(&model, &QAbstractItemModel::rowsMoved);
        QVERIFY(model.update(rows));
        QCOMPARE(changed.size() + inserted.size() + removed.size() + moved.size() + any.size(), 0);
    }

    // Boundary of the 50 % rule: exactly half is in place, one more is refused.
    void resetShareBoundary()
    {
        RowModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        (void)model.update({{u"a"_s, 0}, {u"b"_s, 0}, {u"c"_s, 0}, {u"d"_s, 0}});
        // 2 inserted, 0 removed, largest 6: 2 <= 3 -> in place.
        QVERIFY(model.update({{u"a"_s, 0}, {u"b"_s, 0}, {u"c"_s, 0}, {u"d"_s, 0}, {u"x"_s, 0}, {u"y"_s, 0}}));
        // From 6 to 2 (4 removed, largest 6): 4 > 3 -> refused.
        QVERIFY(!model.update({{u"a"_s, 0}, {u"b"_s, 0}}));
        QCOMPARE(model.rowCount(), 2);
        // From empty to anything: refused (first fill is a reset).
        RowModel empty;
        QAbstractItemModelTester emptyTester(&empty, QAbstractItemModelTester::FailureReportingMode::Fatal);
        QVERIFY(!empty.update({{u"a"_s, 0}}));
    }
};

QTEST_GUILESS_MAIN(TestInPlaceListModelQa)
#include "tst_in_place_list_model_qa.moc"
