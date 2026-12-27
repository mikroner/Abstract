find_package(KDecoration3 REQUIRED)
find_package(KF6CoreAddons 6.0 REQUIRED)
# The exported target is KDecoration3::KDecoration; accept the alternate name
# if a downstream distribution exports that instead.
if(TARGET KDecoration3::KDecoration)
    set(DECO_LIB KDecoration3::KDecoration)
elseif(TARGET KDecoration3::KDecoration3)
    set(DECO_LIB KDecoration3::KDecoration3)
else()
    message(FATAL_ERROR "KDecoration3 was found, but its decoration target is unavailable")
endif()
include(CheckCXXSourceCompiles)
set(CMAKE_REQUIRED_LIBRARIES ${DECO_LIB} Qt6::Gui)
check_cxx_source_compiles("#include <KDecoration3/Decoration>
class Probe : public KDecoration3::Decoration {
void f() { setBorderRadius(KDecoration3::BorderRadius(6.0)); }
};
int main() { return 0; }" ABSTRACT_HAS_BORDER_RADIUS)
unset(CMAKE_REQUIRED_LIBRARIES)
add_library(abstractdecoration MODULE decoration.cpp)
target_link_libraries(abstractdecoration PRIVATE ${DECO_LIB} KF6::CoreAddons KF6::ConfigCore Qt6::Widgets)
if(ABSTRACT_HAS_BORDER_RADIUS)
    target_compile_definitions(abstractdecoration PRIVATE ABSTRACT_HAS_BORDER_RADIUS)
endif()
set_target_properties(abstractdecoration PROPERTIES PREFIX "" OUTPUT_NAME "org.kde.abstract")
install(TARGETS abstractdecoration LIBRARY DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/org.kde.kdecoration3")
