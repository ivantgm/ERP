#pragma once

#include "FramePesquisa.h"

// Notas do manifesto que podem virar uma entrada de compra: as autorizadas, em que uma das empresas e a destinataria.
class FramePesquisaNotaCompra : public FramePesquisa
{
public:
    FramePesquisaNotaCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "manifesto", database)
    {
        SetTitle("Importar nota do manifesto");
        SetRotuloEscolher("&Importar");
        Cadastro().Filtrar(std::vector<ClassCadastro::Filtrado>{ { "papel", "D" }, { "situacao", "A" } });
        SetSize(FromDIP(wxSize(1000, 520)));
        CentreOnParent();
    }
};
