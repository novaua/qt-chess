import QtQuick

// The surface of a menu or a drop-down list in a look with colours of its own (BL-70): the Fluent style paints both
// with a neutral grey picture, which doesn't follow the palette. It lies over that picture, whose shadow stays.
// Classic and high contrast: not there, the style's own shows. For AppMenu and AppComboBox.
Rectangle {
    objectName: "popupTint"
    visible: Theme.look !== "classic"
    radius: Theme.radiusCard
    color: Theme.cardBg
    border.color: Theme.cardStroke
}
