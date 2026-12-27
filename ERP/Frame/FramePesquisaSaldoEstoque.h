#pragma once

#include "ClassEstoque.h"
#include "FramePesquisa.h"

// Consulta do saldo do estoque, por produto, local, lote e validade. Usa a FramePesquisa pela
// procura, pelas paginas e pela ordem, mas nao escolhe um registro: o botao Ver movimentos abre
// os do produto da linha.
class FramePesquisaSaldoEstoque : public FramePesquisa
{
public:
    FramePesquisaSaldoEstoque(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    DataSet Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem) override;
    std::vector<DataSet::Coluna> Colunas(void) const override;
    bool TemRegistros(void) override;
    wxString ProcurarExcluido(const wxString& texto) override;
    void Escolher(void) override;

private:
    wxChoice* m_choAgrupar;
    wxCheckBox* m_chkZerados;

    ClassEstoque::Agrupar Agrupamento(void) const;
};
