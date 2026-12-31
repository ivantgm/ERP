#pragma once

#include "ClassFinanceiro.h"
#include "FramePesquisa.h"

// Extrato de uma conta corrente: o que entrou e saiu dela em um periodo, com o saldo depois de cada
// lancamento. Usa a FramePesquisa pela procura e pelas paginas, e fica aberta: o botao Abrir mostra o
// cadastro do lancamento da linha. O saldo e sempre o da conta, mesmo que a procura esconda alguns.
class FrameExtratoConta : public FramePesquisa
{
public:
    FrameExtratoConta(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    DataSet Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem) override;
    std::vector<DataSet::Coluna> Colunas(void) const override;
    bool TemRegistros(void) override { return true; } // pode abrir antes do primeiro
    wxString ProcurarExcluido(const wxString& texto) override { return L"Nenhum lançamento encontrado."; }
    void Escolher(void) override;

private:
    ClassFinanceiro financeiro;
    std::vector<wxString> contas; // na ordem da lista
    wxChoice* m_choConta;
    wxStaticText* m_lblResumo;

    void MostrarResumo(const wxString& conta, const Periodo& periodo);
    void Abrir(const wxString& id); // lanca ERPException
};
