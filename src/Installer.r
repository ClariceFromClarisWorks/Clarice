#include "Types.r"
resource 'DLOG' (152) {
    {50, 32, 302, 480},
    dBoxProc,
    invisible,
    noGoAway,
    0,
    152,
    "Install Clarice",
    0
};
resource 'DITL' (152) {{
    {214, 328, 236, 428}, Button {enabled, "Install"};
    {214, 230, 236, 310}, Button {enabled, "Cancel"};
    {214, 20, 236, 132}, Button {enabled, "Change..."};
    {4, 4, 160, 444}, UserItem {disabled};
    {169, 20, 188, 426}, CheckBox {enabled, "Back up all Clarice files first (recommended)"};
    {169, 20, 188, 426}, CheckBox {enabled, "Also delete ALL Clarice Data, including /home"};
    {169, 20, 191, 170}, Button {enabled, "Application..."};
    {169, 182, 191, 310}, Button {enabled, "Data..."};
    {198, 318, 245, 438}, UserItem {disabled}
}};
