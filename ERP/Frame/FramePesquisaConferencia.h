#pragma once

#include "FramePesquisa.h"

// As compras que esperam a conferencia (ver ClassConferenciaCompra), sem nenhum valor. Conferir abre a contagem.
class FramePesquisaConferencia : public FramePesquisa
{
public:
    FramePesquisaConferencia(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    DataSet Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem) override;
    std::vector<DataSet::Coluna> Colunas(void) const override;
    bool TemRegistros(void) override;
    wxString ProcurarExcluido(const wxString& texto) override;
    void Escolher(void) override;
};
