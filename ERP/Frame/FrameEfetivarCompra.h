#pragma once

#include "ClassEfetivacaoCompra.h"
#include "FrameBasico.h"
#include "Grid.h"

// O que vai acontecer ao efetivar uma compra, para a pessoa conferir antes: o que entra no estoque e no contas a pagar,
// os precos dos produtos, antes e depois, e o que chama a atencao. Devolve wxID_OK se ela confirmar.
class FrameEfetivarCompra : public FrameBasico<wxDialog>
{
public:
    FrameEfetivarCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const ClassEfetivacaoCompra::Previa& previa);
};
