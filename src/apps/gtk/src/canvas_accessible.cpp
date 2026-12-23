#include "canvas_accessible.hpp"

#include <cmath>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "host/automation_ids.hpp"

// Two GObject types, written in C style since gtkmm wraps none of GtkAccessible's virtual
// functions: DdCanvasItem, one accessible object per canvas item, and DdCanvasArea, a drawing area
// whose first accessible child is the first item (a drawing area has no child widgets).

namespace {

namespace ids = dd::host::automation_id;
using dd::canvas::AccessibleItem;

// ── DdCanvasItem ──

struct DdCanvasItem {
    GObject parent_instance;
    GtkAccessibleRole role;
    GtkATContext* context; ///< made on first use
    GtkWidget* area; ///< the parent; unowned (the area owns its items and clears this first)
    DdCanvasItem* next; ///< the next sibling; unowned (the area owns it)
    char* automation_id;
    int x, y, width, height; ///< in the area's coordinates
    bool disposed; ///< makes no context while it goes (as GtkStackPage does)
    // What GTK was last told, so an update that only moves the item (a zoom) tells it nothing.
    char* label;
    bool selected;
    bool told; ///< whether GTK was told anything yet
};

struct DdCanvasItemClass {
    GObjectClass parent_class;
};

enum { kItemPropRole = 1 };

void dd_canvas_item_accessible_init(GtkAccessibleInterface* iface);

G_DEFINE_TYPE_WITH_CODE(DdCanvasItem, dd_canvas_item, G_TYPE_OBJECT,
    G_IMPLEMENT_INTERFACE(GTK_TYPE_ACCESSIBLE, dd_canvas_item_accessible_init))

#define DD_CANVAS_ITEM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), dd_canvas_item_get_type(), DdCanvasItem))

void dd_canvas_item_init(DdCanvasItem* self) { self->role = GTK_ACCESSIBLE_ROLE_TREE_ITEM; }

void dd_canvas_item_get_property(GObject* object, guint id, GValue* value, GParamSpec* spec)
{
    if (id == kItemPropRole) {
        g_value_set_enum(value, DD_CANVAS_ITEM(object)->role);
    } else {
        G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, spec);
    }
}

void dd_canvas_item_set_property(GObject* object, guint id, const GValue* value, GParamSpec* spec)
{
    if (id == kItemPropRole) {
        DD_CANVAS_ITEM(object)->role = static_cast<GtkAccessibleRole>(g_value_get_enum(value));
    } else {
        G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, spec);
    }
}

// The context goes in dispose, not finalize: letting go of it calls back into the item.
void dd_canvas_item_dispose(GObject* object)
{
    auto* self = DD_CANVAS_ITEM(object);
    self->disposed = true;
    g_clear_object(&self->context);
    G_OBJECT_CLASS(dd_canvas_item_parent_class)->dispose(object);
}

void dd_canvas_item_finalize(GObject* object)
{
    auto* self = DD_CANVAS_ITEM(object);
    g_free(self->automation_id);
    g_free(self->label);
    G_OBJECT_CLASS(dd_canvas_item_parent_class)->finalize(object);
}

void dd_canvas_item_class_init(DdCanvasItemClass* klass)
{
    auto* object = G_OBJECT_CLASS(klass);
    object->get_property = dd_canvas_item_get_property;
    object->set_property = dd_canvas_item_set_property;
    object->dispose = dd_canvas_item_dispose;
    object->finalize = dd_canvas_item_finalize;
    g_object_class_override_property(object, kItemPropRole, "accessible-role");
}

GtkATContext* dd_canvas_item_get_at_context(GtkAccessible* accessible)
{
    auto* self = DD_CANVAS_ITEM(accessible);
    if (!self->context) {
        if (!self->area || self->disposed) {
            return nullptr;
        }
        self->context
            = gtk_at_context_create(self->role, accessible, gtk_widget_get_display(self->area));
        if (!self->context) {
            return nullptr;
        }
    }
    return GTK_AT_CONTEXT(g_object_ref(self->context));
}

gboolean dd_canvas_item_get_platform_state(GtkAccessible*, GtkAccessiblePlatformState)
{
    return FALSE;
}

GtkAccessible* dd_canvas_item_get_parent(GtkAccessible* accessible)
{
    auto* self = DD_CANVAS_ITEM(accessible);
    return self->area ? GTK_ACCESSIBLE(g_object_ref(self->area)) : nullptr;
}

GtkAccessible* dd_canvas_item_get_first_child(GtkAccessible*) { return nullptr; }

GtkAccessible* dd_canvas_item_get_next_sibling(GtkAccessible* accessible)
{
    auto* self = DD_CANVAS_ITEM(accessible);
    return self->next ? GTK_ACCESSIBLE(g_object_ref(self->next)) : nullptr;
}

gboolean dd_canvas_item_get_bounds(
    GtkAccessible* accessible, int* x, int* y, int* width, int* height)
{
    const auto* self = DD_CANVAS_ITEM(accessible);
    *x = self->x;
    *y = self->y;
    *width = self->width;
    *height = self->height;
    return TRUE;
}

#if GTK_CHECK_VERSION(4, 22, 0)
char* dd_canvas_item_get_accessible_id(GtkAccessible* accessible)
{
    return g_strdup(DD_CANVAS_ITEM(accessible)->automation_id);
}
#endif

void dd_canvas_item_accessible_init(GtkAccessibleInterface* iface)
{
    iface->get_at_context = dd_canvas_item_get_at_context;
    iface->get_platform_state = dd_canvas_item_get_platform_state;
    iface->get_accessible_parent = dd_canvas_item_get_parent;
    iface->get_first_accessible_child = dd_canvas_item_get_first_child;
    iface->get_next_accessible_sibling = dd_canvas_item_get_next_sibling;
    iface->get_bounds = dd_canvas_item_get_bounds;
#if GTK_CHECK_VERSION(4, 22, 0)
    iface->get_accessible_id = dd_canvas_item_get_accessible_id;
#endif
}

// ── DdCanvasArea ──

struct DdCanvasArea {
    GtkDrawingArea parent_instance;
    GPtrArray* items; ///< DdCanvasItem, owned, in order
};

struct DdCanvasAreaClass {
    GtkDrawingAreaClass parent_class;
};

void dd_canvas_area_accessible_init(GtkAccessibleInterface* iface);

G_DEFINE_TYPE_WITH_CODE(DdCanvasArea, dd_canvas_area, GTK_TYPE_DRAWING_AREA,
    G_IMPLEMENT_INTERFACE(GTK_TYPE_ACCESSIBLE, dd_canvas_area_accessible_init))

#define DD_CANVAS_AREA(o) (G_TYPE_CHECK_INSTANCE_CAST((o), dd_canvas_area_get_type(), DdCanvasArea))
#define DD_IS_CANVAS_AREA(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), dd_canvas_area_get_type()))

/// The free function of the area's array: a slot taken by set_canvas_items is null.
void unref_item(gpointer item)
{
    if (item) {
        g_object_unref(item);
    }
}

/// Lets go of `items` (a GPtrArray of DdCanvasItem, which no one else reaches any more), telling
/// each it has no parent any more.
void release_items(GPtrArray* items)
{
    for (guint i = 0; i < items->len; ++i) {
        if (auto* item = static_cast<DdCanvasItem*>(g_ptr_array_index(items, i))) {
            item->area = nullptr;
            item->next = nullptr;
        }
    }
    g_ptr_array_unref(items);
}

void dd_canvas_area_init(DdCanvasArea* self)
{
    self->items = g_ptr_array_new_with_free_func(unref_item);
}

void dd_canvas_area_dispose(GObject* object)
{
    // Take the list away before letting go of it: an item going may ask the area for its children.
    if (GPtrArray* items = std::exchange(DD_CANVAS_AREA(object)->items, nullptr)) {
        release_items(items);
    }
    G_OBJECT_CLASS(dd_canvas_area_parent_class)->dispose(object);
}

void dd_canvas_area_class_init(DdCanvasAreaClass* klass)
{
    G_OBJECT_CLASS(klass)->dispose = dd_canvas_area_dispose;
}

GtkAccessibleInterface* area_parent_accessible = nullptr;

GtkAccessible* dd_canvas_area_get_first_child(GtkAccessible* accessible)
{
    auto* self = DD_CANVAS_AREA(accessible);
    if (self->items && self->items->len > 0) {
        return GTK_ACCESSIBLE(g_object_ref(g_ptr_array_index(self->items, 0)));
    }
    return area_parent_accessible->get_first_accessible_child(accessible);
}

void dd_canvas_area_accessible_init(GtkAccessibleInterface* iface)
{
    area_parent_accessible
        = static_cast<GtkAccessibleInterface*>(g_type_interface_peek_parent(iface));
    iface->get_first_accessible_child = dd_canvas_area_get_first_child;
}

/// The automation id the item goes by (host/automation_ids.hpp).
std::string automation_id_of(const AccessibleItem& item)
{
    switch (item.kind) {
    case AccessibleItem::Kind::Element:
    case AccessibleItem::Kind::Line:
        return ids::item(item.id);
    case AccessibleItem::Kind::Group:
        return ids::group(item.id);
    case AccessibleItem::Kind::Decoration:
        return ids::decoration(item.id);
    case AccessibleItem::Kind::ConnectHandle:
        return std::string(ids::kConnectHandle);
    case AccessibleItem::Kind::Corner:
        return ids::corner(std::to_string(item.corner));
    case AccessibleItem::Kind::SourceEnd:
        return std::string(ids::kSourceEnd);
    case AccessibleItem::Kind::TargetEnd:
        return std::string(ids::kTargetEnd);
    case AccessibleItem::Kind::RotateHandle:
        return std::string(ids::kRotateHandle);
    }
    return { };
}

/// What a screen reader says for the item: an element's or a group's name, a line's label, a
/// decoration's text, or what a handle does.
const char* label_of(const AccessibleItem& item)
{
    switch (item.kind) {
    case AccessibleItem::Kind::Element:
    case AccessibleItem::Kind::Line:
    case AccessibleItem::Kind::Group:
    case AccessibleItem::Kind::Decoration:
        return item.name.c_str();
    case AccessibleItem::Kind::ConnectHandle:
        return "Connect: drag to another element";
    case AccessibleItem::Kind::Corner:
        return "Resize: drag, or double-click to fit the content";
    case AccessibleItem::Kind::SourceEnd:
        return "Source end: drag to another element to reconnect";
    case AccessibleItem::Kind::TargetEnd:
        return "Target end: drag to another element to reconnect";
    case AccessibleItem::Kind::RotateHandle:
        return "Rotate: drag to turn";
    }
    return "";
}

bool is_handle(const AccessibleItem& item)
{
    return item.kind != AccessibleItem::Kind::Element && item.kind != AccessibleItem::Kind::Line
        && item.kind != AccessibleItem::Kind::Group
        && item.kind != AccessibleItem::Kind::Decoration;
}

} // namespace

namespace dd::gtk {

GtkWidget* canvas_area_new()
{
    return GTK_WIDGET(g_object_new(
        dd_canvas_area_get_type(), "accessible-role", GTK_ACCESSIBLE_ROLE_TREE, nullptr));
}

void set_canvas_items(GtkWidget* widget, const std::vector<AccessibleItem>& items)
{
    g_return_if_fail(DD_IS_CANVAS_AREA(widget));
    auto* area = DD_CANVAS_AREA(widget);
    if (!area->items) {
        return; // disposed
    }
    GPtrArray* old = area->items;
    // Each kept item's slot in `old`, by its id (always set: it is given right after g_object_new).
    std::unordered_map<std::string_view, guint> slots;
    slots.reserve(old->len);
    for (guint i = 0; i < old->len; ++i) {
        slots.emplace(static_cast<DdCanvasItem*>(g_ptr_array_index(old, i))->automation_id, i);
    }
    GPtrArray* now = g_ptr_array_new_full(static_cast<guint>(items.size()), unref_item);
    for (const auto& item : items) {
        const std::string id = automation_id_of(item);
        const GtkAccessibleRole role
            = is_handle(item) ? GTK_ACCESSIBLE_ROLE_BUTTON : GTK_ACCESSIBLE_ROLE_TREE_ITEM;
        DdCanvasItem* object = nullptr;
        if (auto at = slots.find(id); at != slots.end()) {
            gpointer& slot = g_ptr_array_index(old, at->second); // taken at most once: erased below
            if (auto* kept = static_cast<DdCanvasItem*>(slot); kept->role == role) {
                object = kept; // its reference moves to `now`
                slot = nullptr;
            }
            slots.erase(at);
        }
        if (!object) {
            object = DD_CANVAS_ITEM(
                g_object_new(dd_canvas_item_get_type(), "accessible-role", role, nullptr));
            object->automation_id = g_strdup(id.c_str());
        }
        object->area = widget;
        // Whole pixels that cover the item.
        const double x0 = std::floor(item.bounds.x), y0 = std::floor(item.bounds.y);
        object->x = static_cast<int>(x0);
        object->y = static_cast<int>(y0);
        object->width = static_cast<int>(std::ceil(item.bounds.x + item.bounds.width) - x0);
        object->height = static_cast<int>(std::ceil(item.bounds.y + item.bounds.height) - y0);
        g_ptr_array_add(now, object);
    }
    // Publish and link the whole new list before GTK hears of any of it (it may walk the siblings),
    // and let go of the old one last, when nothing reaches it.
    area->items = now;
    std::vector<bool> moved(now->len);
    for (guint i = 0; i < now->len; ++i) {
        auto* object = static_cast<DdCanvasItem*>(g_ptr_array_index(now, i));
        auto* next = i + 1 < now->len ? static_cast<DdCanvasItem*>(g_ptr_array_index(now, i + 1))
                                      : nullptr;
        moved[i] = !object->told || object->next != next;
        object->next = next;
    }
    for (guint i = 0; i < now->len; ++i) {
        auto* object = static_cast<DdCanvasItem*>(g_ptr_array_index(now, i));
        auto* accessible = GTK_ACCESSIBLE(object);
        if (moved[i]) {
            gtk_accessible_set_accessible_parent(accessible, GTK_ACCESSIBLE(widget),
                object->next ? GTK_ACCESSIBLE(object->next) : nullptr);
        }
        const auto& item = items[i];
        const char* label = label_of(item);
        if (!object->told || g_strcmp0(object->label, label) != 0) {
            gtk_accessible_update_property(accessible, GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
            g_free(object->label);
            object->label = g_strdup(label);
        }
        if (!is_handle(item) && (!object->told || object->selected != item.selected)) {
            gtk_accessible_update_state(
                accessible, GTK_ACCESSIBLE_STATE_SELECTED, item.selected, -1);
            object->selected = item.selected;
        }
        object->told = true;
    }
    release_items(old);
}

} // namespace dd::gtk
