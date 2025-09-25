#include "tr_scope.h"

namespace tr
{

scoped_object::scoped_object()
{
}

scoped_object::~scoped_object()
{
}

scope_guard::scope_guard(scoped_object& obj)
    : obj_(obj)
{
    obj_.apply();
}

scope_guard::~scope_guard()
{
    obj_.unapply();
}

} // namespace tr
