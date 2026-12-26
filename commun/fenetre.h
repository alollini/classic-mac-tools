/* fenetre.h - la fenêtre revient où elle était (Plume, PlumeWeb).
 * Même écran que la dernière fois, ou plus grand : on n'y touche pas, même si elle en
 * sort un peu. Écran plus petit (« Room available » de ShapeShiftShaver r80, le même
 * disque sur un autre ordinateur) : ramenée dedans, et réduite seulement si elle n'y tient pas. */
#ifndef FENETRE_H
#define FENETRE_H
/* avant_l, avant_h : l'écran quand la place a été notée. 0 : inconnu (réglages d'une version
 * précédente) ; on n'y touche alors que si elle est plus grande que l'écran, ou si sa case de
 * taille en sort à droite et en bas. Vrai : elle a bougé. */
static Boolean fenetre_remettre(Rect *r, const Rect *ecran, short avant_l, short avant_h, short l_min, short h_min)
{
    enum { BORD = 6, HAUT = 42 };                 /* barre des menus, barre de titre */
    short l = (short)(ecran->right - ecran->left), h = (short)(ecran->bottom - ecran->top), d;
    Rect a = *r;
    if (avant_l <= 0 || avant_h <= 0) {
        if ((a.right <= ecran->right || a.bottom <= ecran->bottom) && a.right - a.left <= l && a.bottom - a.top <= h - HAUT) return false;
    } else if (l >= avant_l && h >= avant_h) return false;
    if ((d = (short)(r->right - (ecran->right - BORD))) > 0) { r->left = (short)(r->left - d); r->right = (short)(r->right - d); }
    if ((d = (short)(r->bottom - (ecran->bottom - BORD))) > 0) { r->top = (short)(r->top - d); r->bottom = (short)(r->bottom - d); }
    if (r->left < ecran->left + BORD && a.left > r->left) r->left = (short)(ecran->left + BORD);
    if (r->top < ecran->top + HAUT) r->top = (short)(ecran->top + HAUT);
    if (r->right - r->left < l_min) r->right = (short)(r->left + l_min);
    if (r->bottom - r->top < h_min) r->bottom = (short)(r->top + h_min);
    return r->left != a.left || r->top != a.top || r->right != a.right || r->bottom != a.bottom;
}
#endif
