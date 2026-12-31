#pragma once

#include "ClassInutilizacao.h"
#include "ClassManifesto.h"
#include "FramePesquisa.h"

// O que foi feito com os numeros da NF-e e da NFC-e que ficaram sem uso (ver ClassInutilizacao): as faixas ja registradas ou inutilizadas na Sefaz e,
// pelo botao Numeros sem uso, as que falta resolver.
//
// Nao e um cadastro, porque uma faixa registrada nao muda. Usa a FramePesquisa como o FrameManifesto: fica aberta, e os botoes
// agem nas linhas selecionadas.
class FrameInutilizacao : public FramePesquisa
{
public:
    FrameInutilizacao(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    bool TemRegistros(void) override { return true; } // e aqui que elas chegam
    wxString ProcurarExcluido(const wxString& texto) override;
    void Escolher(void) override; // Ver detalhes

private:
    std::vector<ClassManifesto::Empresa> empresas;
    wxChoice* m_choEmpresa;
    wxChoice* m_choSituacao;
    wxStaticText* m_lblEstado; // o que a Sefaz da empresa pede

    const ClassManifesto::Empresa& Empresa(void) const;
    void AplicarFiltros(void);
    void MostrarEstado(void);
    void MostrarSemUso(void);
    std::vector<wxString> Escolhidas(void) const; // lanca ERPException se nao houver
    void Reenviar(void);
    void SalvarXML(void);
    void Excluir(void);
};
