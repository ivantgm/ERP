#pragma once

#include "ClassGrade.h"
#include "FrameBasico.h"
#include <map>
#include <vector>

class Grid;

// Gerador de grade de uma familia (ver ClassGrade): a pessoa informa os valores de cada opcao, um
// em cada linha, confere na tabela os produtos que vao ser criados e pode mudar o SKU ou tirar
// algum. Devolve wxID_OK se criou.
class FrameGrade : public FrameBasico<wxDialog>
{
public:
    // Lanca ERPException se a familia nao tiver opcoes.
    FrameGrade(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& familia);

private:
    struct Ajuste // do que a pessoa mudou em uma combinacao
    {
        wxString sku;
        bool tirado = false;
    };

    std::shared_ptr<ClassDatabase> database;
    ClassGrade grade;
    std::vector<ClassGrade::Item> itens; // na ordem da tabela
    std::map<ClassGrade::Textos, Ajuste> ajustes; // pelos valores
    std::vector<wxString> unidades; // id de cada opcao
    wxChoice* m_choModelo;
    wxTextCtrl* m_txtSKU;
    wxChoice* m_choUnidade;
    wxChoice* m_choLote;
    wxTextCtrl* m_txtPreco;
    std::vector<wxTextCtrl*> m_valores; // um para cada opcao
    Grid* m_grid;
    wxStaticText* m_lblTotal;
    wxButton* m_btnCriar;

    void EscolherModelo(void);
    void Mostrar(void);
    void MudarSKU(void);
    void Tirar(void);
    void Criar(void);
};
