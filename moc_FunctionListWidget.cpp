/****************************************************************************
** Meta object code from reading C++ file 'FunctionListWidget.h'
**
** Created by: The Qt Meta Object Compiler version 68 (Qt 6.4.2)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include <memory>
#include "ui/widgets/FunctionListWidget.h"
#include <QtGui/qtextcursor.h>
#include <QtCore/qmetatype.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'FunctionListWidget.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 68
#error "This file was generated using the moc from 6.4.2. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

#ifndef Q_CONSTINIT
#define Q_CONSTINIT
#endif

QT_BEGIN_MOC_NAMESPACE
QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
namespace {
struct qt_meta_stringdata_FunctionListWidget_t {
    uint offsetsAndSizes[46];
    char stringdata0[19];
    char stringdata1[17];
    char stringdata2[1];
    char stringdata3[9];
    char stringdata4[5];
    char stringdata5[20];
    char stringdata6[22];
    char stringdata7[11];
    char stringdata8[18];
    char stringdata9[11];
    char stringdata10[20];
    char stringdata11[22];
    char stringdata12[13];
    char stringdata13[14];
    char stringdata14[17];
    char stringdata15[5];
    char stringdata16[4];
    char stringdata17[14];
    char stringdata18[12];
    char stringdata19[14];
    char stringdata20[4];
    char stringdata21[16];
    char stringdata22[5];
};
#define QT_MOC_LITERAL(ofs, len) \
    uint(sizeof(qt_meta_stringdata_FunctionListWidget_t::offsetsAndSizes) + ofs), len 
Q_CONSTINIT static const qt_meta_stringdata_FunctionListWidget_t qt_meta_stringdata_FunctionListWidget = {
    {
        QT_MOC_LITERAL(0, 18),  // "FunctionListWidget"
        QT_MOC_LITERAL(19, 16),  // "functionSelected"
        QT_MOC_LITERAL(36, 0),  // ""
        QT_MOC_LITERAL(37, 8),  // "Function"
        QT_MOC_LITERAL(46, 4),  // "func"
        QT_MOC_LITERAL(51, 19),  // "requestEditFunction"
        QT_MOC_LITERAL(71, 21),  // "requestDeleteFunction"
        QT_MOC_LITERAL(93, 10),  // "functionId"
        QT_MOC_LITERAL(104, 17),  // "requestEditFolder"
        QT_MOC_LITERAL(122, 10),  // "folderName"
        QT_MOC_LITERAL(133, 19),  // "requestDeleteFolder"
        QT_MOC_LITERAL(153, 21),  // "functionDoubleClicked"
        QT_MOC_LITERAL(175, 12),  // "functionName"
        QT_MOC_LITERAL(188, 13),  // "onItemClicked"
        QT_MOC_LITERAL(202, 16),  // "QTreeWidgetItem*"
        QT_MOC_LITERAL(219, 4),  // "item"
        QT_MOC_LITERAL(224, 3),  // "col"
        QT_MOC_LITERAL(228, 13),  // "onAddFunction"
        QT_MOC_LITERAL(242, 11),  // "onAddFolder"
        QT_MOC_LITERAL(254, 13),  // "onContextMenu"
        QT_MOC_LITERAL(268, 3),  // "pos"
        QT_MOC_LITERAL(272, 15),  // "onSearchChanged"
        QT_MOC_LITERAL(288, 4)   // "text"
    },
    "FunctionListWidget",
    "functionSelected",
    "",
    "Function",
    "func",
    "requestEditFunction",
    "requestDeleteFunction",
    "functionId",
    "requestEditFolder",
    "folderName",
    "requestDeleteFolder",
    "functionDoubleClicked",
    "functionName",
    "onItemClicked",
    "QTreeWidgetItem*",
    "item",
    "col",
    "onAddFunction",
    "onAddFolder",
    "onContextMenu",
    "pos",
    "onSearchChanged",
    "text"
};
#undef QT_MOC_LITERAL
} // unnamed namespace

Q_CONSTINIT static const uint qt_meta_data_FunctionListWidget[] = {

 // content:
      10,       // revision
       0,       // classname
       0,    0, // classinfo
      11,   14, // methods
       0,    0, // properties
       0,    0, // enums/sets
       0,    0, // constructors
       0,       // flags
       6,       // signalCount

 // signals: name, argc, parameters, tag, flags, initial metatype offsets
       1,    1,   80,    2, 0x06,    1 /* Public */,
       5,    1,   83,    2, 0x06,    3 /* Public */,
       6,    1,   86,    2, 0x06,    5 /* Public */,
       8,    1,   89,    2, 0x06,    7 /* Public */,
      10,    1,   92,    2, 0x06,    9 /* Public */,
      11,    1,   95,    2, 0x06,   11 /* Public */,

 // slots: name, argc, parameters, tag, flags, initial metatype offsets
      13,    2,   98,    2, 0x08,   13 /* Private */,
      17,    0,  103,    2, 0x08,   16 /* Private */,
      18,    0,  104,    2, 0x08,   17 /* Private */,
      19,    1,  105,    2, 0x08,   18 /* Private */,
      21,    1,  108,    2, 0x08,   20 /* Private */,

 // signals: parameters
    QMetaType::Void, 0x80000000 | 3,    4,
    QMetaType::Void, 0x80000000 | 3,    2,
    QMetaType::Void, QMetaType::Int,    7,
    QMetaType::Void, QMetaType::QString,    9,
    QMetaType::Void, QMetaType::QString,    9,
    QMetaType::Void, QMetaType::QString,   12,

 // slots: parameters
    QMetaType::Void, 0x80000000 | 14, QMetaType::Int,   15,   16,
    QMetaType::Void,
    QMetaType::Void,
    QMetaType::Void, QMetaType::QPoint,   20,
    QMetaType::Void, QMetaType::QString,   22,

       0        // eod
};

Q_CONSTINIT const QMetaObject FunctionListWidget::staticMetaObject = { {
    QMetaObject::SuperData::link<QWidget::staticMetaObject>(),
    qt_meta_stringdata_FunctionListWidget.offsetsAndSizes,
    qt_meta_data_FunctionListWidget,
    qt_static_metacall,
    nullptr,
    qt_incomplete_metaTypeArray<qt_meta_stringdata_FunctionListWidget_t,
        // Q_OBJECT / Q_GADGET
        QtPrivate::TypeAndForceComplete<FunctionListWidget, std::true_type>,
        // method 'functionSelected'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<Function, std::false_type>,
        // method 'requestEditFunction'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const Function &, std::false_type>,
        // method 'requestDeleteFunction'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<int, std::false_type>,
        // method 'requestEditFolder'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QString &, std::false_type>,
        // method 'requestDeleteFolder'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QString &, std::false_type>,
        // method 'functionDoubleClicked'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QString &, std::false_type>,
        // method 'onItemClicked'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<QTreeWidgetItem *, std::false_type>,
        QtPrivate::TypeAndForceComplete<int, std::false_type>,
        // method 'onAddFunction'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'onAddFolder'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        // method 'onContextMenu'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QPoint &, std::false_type>,
        // method 'onSearchChanged'
        QtPrivate::TypeAndForceComplete<void, std::false_type>,
        QtPrivate::TypeAndForceComplete<const QString &, std::false_type>
    >,
    nullptr
} };

void FunctionListWidget::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    if (_c == QMetaObject::InvokeMetaMethod) {
        auto *_t = static_cast<FunctionListWidget *>(_o);
        (void)_t;
        switch (_id) {
        case 0: _t->functionSelected((*reinterpret_cast< std::add_pointer_t<Function>>(_a[1]))); break;
        case 1: _t->requestEditFunction((*reinterpret_cast< std::add_pointer_t<Function>>(_a[1]))); break;
        case 2: _t->requestDeleteFunction((*reinterpret_cast< std::add_pointer_t<int>>(_a[1]))); break;
        case 3: _t->requestEditFolder((*reinterpret_cast< std::add_pointer_t<QString>>(_a[1]))); break;
        case 4: _t->requestDeleteFolder((*reinterpret_cast< std::add_pointer_t<QString>>(_a[1]))); break;
        case 5: _t->functionDoubleClicked((*reinterpret_cast< std::add_pointer_t<QString>>(_a[1]))); break;
        case 6: _t->onItemClicked((*reinterpret_cast< std::add_pointer_t<QTreeWidgetItem*>>(_a[1])),(*reinterpret_cast< std::add_pointer_t<int>>(_a[2]))); break;
        case 7: _t->onAddFunction(); break;
        case 8: _t->onAddFolder(); break;
        case 9: _t->onContextMenu((*reinterpret_cast< std::add_pointer_t<QPoint>>(_a[1]))); break;
        case 10: _t->onSearchChanged((*reinterpret_cast< std::add_pointer_t<QString>>(_a[1]))); break;
        default: ;
        }
    } else if (_c == QMetaObject::IndexOfMethod) {
        int *result = reinterpret_cast<int *>(_a[0]);
        {
            using _t = void (FunctionListWidget::*)(Function );
            if (_t _q_method = &FunctionListWidget::functionSelected; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 0;
                return;
            }
        }
        {
            using _t = void (FunctionListWidget::*)(const Function & );
            if (_t _q_method = &FunctionListWidget::requestEditFunction; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 1;
                return;
            }
        }
        {
            using _t = void (FunctionListWidget::*)(int );
            if (_t _q_method = &FunctionListWidget::requestDeleteFunction; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 2;
                return;
            }
        }
        {
            using _t = void (FunctionListWidget::*)(const QString & );
            if (_t _q_method = &FunctionListWidget::requestEditFolder; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 3;
                return;
            }
        }
        {
            using _t = void (FunctionListWidget::*)(const QString & );
            if (_t _q_method = &FunctionListWidget::requestDeleteFolder; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 4;
                return;
            }
        }
        {
            using _t = void (FunctionListWidget::*)(const QString & );
            if (_t _q_method = &FunctionListWidget::functionDoubleClicked; *reinterpret_cast<_t *>(_a[1]) == _q_method) {
                *result = 5;
                return;
            }
        }
    }
}

const QMetaObject *FunctionListWidget::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *FunctionListWidget::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_meta_stringdata_FunctionListWidget.stringdata0))
        return static_cast<void*>(this);
    return QWidget::qt_metacast(_clname);
}

int FunctionListWidget::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QWidget::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 11)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 11;
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 11)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 11;
    }
    return _id;
}

// SIGNAL 0
void FunctionListWidget::functionSelected(Function _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))) };
    QMetaObject::activate(this, &staticMetaObject, 0, _a);
}

// SIGNAL 1
void FunctionListWidget::requestEditFunction(const Function & _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))) };
    QMetaObject::activate(this, &staticMetaObject, 1, _a);
}

// SIGNAL 2
void FunctionListWidget::requestDeleteFunction(int _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))) };
    QMetaObject::activate(this, &staticMetaObject, 2, _a);
}

// SIGNAL 3
void FunctionListWidget::requestEditFolder(const QString & _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))) };
    QMetaObject::activate(this, &staticMetaObject, 3, _a);
}

// SIGNAL 4
void FunctionListWidget::requestDeleteFolder(const QString & _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))) };
    QMetaObject::activate(this, &staticMetaObject, 4, _a);
}

// SIGNAL 5
void FunctionListWidget::functionDoubleClicked(const QString & _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(std::addressof(_t1))) };
    QMetaObject::activate(this, &staticMetaObject, 5, _a);
}
QT_WARNING_POP
QT_END_MOC_NAMESPACE
