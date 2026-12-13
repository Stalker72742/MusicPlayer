import QtQuick
import QtQuick.Dialogs
import SoundLink 1.0

// The right-click menu of an artist, album or genre: its tracks and its picture.
Item {
    id: root

    property string kind: ""
    property string key: ""

    function openAt(point, groupKind, groupKey, withOpen) {
        kind = groupKind;
        key = groupKey;

        const k = groupKind;
        const g = groupKey;
        const some = CatalogViewModel.trackIdsOf(k, g).length > 0;
        menu.openAt(point, [
            !some ? null : { text: "Play", icon: "play", action: () => CatalogViewModel.playGroup(k, g) },
            !some ? null : { text: "Add to queue", icon: "queue", action: () => QueueViewModel.current.addSource({ kind: k, key: g }) },
            withOpen ? { text: "Open", icon: "library", action: () => CatalogViewModel.open(k, g) } : null,
            !some ? null : { text: "Add to playlist", icon: "list", action: () => tracks.openPlaylistsAt(point, CatalogViewModel.trackIdsOf(k, g)) },
            !some ? null : { text: "Properties of all tracks…", icon: "tag", action: () => LibraryViewModel.openProperties(CatalogViewModel.trackIdsOf(k, g)) },
            some || withOpen ? { separator: true } : null,
            { text: "Choose image…", icon: "folder", action: () => imageDialog.open() },
            { text: "Find image online", icon: "globe", action: () => CatalogViewModel.findImageOnlineOf(k, g) },
            CatalogViewModel.hasImageOf(k, g) ? { text: "Remove image", icon: "trash", action: () => CatalogViewModel.removeImageOf(k, g) } : null,
            { text: "Show image in folder", icon: "external", action: () => CatalogViewModel.showImageInFolderOf(k, g) }
        ]);
    }

    ContextMenu { id: menu }
    TrackMenu { id: tracks }
    ConfirmDialog { id: errorDialog }

    FileDialog {
        id: imageDialog
        title: "Choose an image for " + CatalogViewModel.nameOf(root.kind, root.key)
        nameFilters: ["Images (*.jpg *.jpeg *.png *.webp *.svg *.gif *.bmp)"]
        onAccepted: {
            const problem = CatalogViewModel.setImageOf(root.kind, root.key, selectedFile);
            if (problem.length > 0)
                errorDialog.ask("Could not set the image", problem, "OK", () => {});
        }
    }
}
