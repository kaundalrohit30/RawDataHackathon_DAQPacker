// ============================================================
// compare_digis.C
//
// Compare original and repacked HGCAL digi histograms.
//
// ROOT directory structure:
//
// File 1:
//   plotsDigis/
//      h_adc
//      h_adcm1
//      h_tot
//      h_toa
//      h_cm
//      h_tctp
//
// File 2:
//   plotsDigis/
//      ADC
//      ADCm1
//      TOT
//      TOA
//      CM
//      TCTP
//
// All plots are displayed and saved as PNG and PDF files
// in the current working directory.
// ============================================================

#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>

#include "TFile.h"
#include "TDirectory.h"
#include "TCanvas.h"
#include "TH1.h"
#include "TH2.h"
#include "TH2D.h"
#include "TLegend.h"
#include "TStyle.h"
#include "TPad.h"
#include "TLine.h"
#include "TString.h"
#include "TROOT.h"
#include "TPaveStats.h"

using namespace std;

// Save each canvas in the current working directory.
void saveCanvas(TCanvas* canvas, const char* quantity, const char* suffix = "") {
    TString base = Form("%s%s", quantity, suffix);
    canvas->Modified();
    canvas->Update();
    canvas->SaveAs(base + ".png");
    canvas->SaveAs(base + ".pdf");
}



// ============================================================
// Structure for 1D histograms
// ============================================================

struct Hist1DInfo {

    const char* name1;
    const char* name2;
    const char* title;

};


// ============================================================
// Structure for 2D histograms
// ============================================================

struct Hist2DInfo {

    const char* name1;
    const char* name2;
    const char* title;

};


// ============================================================
// Draw 1D histogram overlay
// ============================================================

void drawOverlay(
    TDirectory* dir1,
    TDirectory* dir2,
    const char* name1,
    const char* name2,
    const char* quantity
) {

    TH1* h1 = dynamic_cast<TH1*>(dir1->Get(name1));
    TH1* h2 = dynamic_cast<TH1*>(dir2->Get(name2));

    if (!h1 || !h2) {

        cout << "Missing histogram: " << quantity << endl;

        return;
    }

    TH1* hist1 = dynamic_cast<TH1*>(
        h1->Clone(Form("_%s", quantity))
    );

    TH1* hist2 = dynamic_cast<TH1*>(
        h2->Clone(Form("_%s", quantity))
    );

    hist1->SetDirectory(nullptr);
    hist2->SetDirectory(nullptr);

    hist1->SetLineColor(kBlue + 1);
    hist1->SetLineWidth(2);

    hist2->SetLineColor(kRed + 1);
    hist2->SetLineWidth(2);

    hist1->SetTitle(
        Form("%s Distribution;%s;Entries",
             quantity, quantity)
    );

    double maximum = max(
        hist1->GetMaximum(),
        hist2->GetMaximum()
    );

    TCanvas* c = new TCanvas(
        Form("canvas_%s", quantity),
        Form("%s Comparison", quantity),
        1200, 900
    );

    c->SetLeftMargin(0.13);
    c->SetRightMargin(0.05);
    c->SetBottomMargin(0.13);
    c->SetTopMargin(0.08);
    //c->SetGrid();
    c->SetLogy();

    // Disable per-histogram stat boxes on overlays: ROOT would otherwise
    // draw two overlapping boxes. The legend identifies both distributions.
    hist1->SetStats(111110);
    hist2->SetStats(111110);

    hist1->SetMinimum(0.5);
    hist1->SetMaximum(maximum * 1.5);

    hist1->SetLineColor(kBlue);
    hist1->SetLineStyle(1);       // Solid line
    hist1->SetLineWidth(4);

    // Repacked DIGIs
    hist2->SetLineColor(kRed);
    hist2->SetLineStyle(1);       // Dashed line
    hist2->SetLineWidth(2);

    hist1->Draw("HIST");
    hist2->Draw("HIST SAME");

    TLegend* legend = new TLegend(
        0.62, 0.78, 0.92, 0.90
    );

    legend->AddEntry(hist1, "Original DIGIs", "l");
    legend->AddEntry(hist2, "Repacked DIGIs", "l");

    legend->Draw();

    saveCanvas(c, quantity, "_overlay");

    cout << "Displayed and saved 1D overlay: " << quantity << endl;

}


// ============================================================
// Draw 2D histograms side by side
// ============================================================

void draw2DComparison(
    TDirectory* dir1,
    TDirectory* dir2,
    const char* name1,
    const char* name2,
    const char* quantity
) {

    TH2* h1 = dynamic_cast<TH2*>(dir1->Get(name1));
    TH2* h2 = dynamic_cast<TH2*>(dir2->Get(name2));

    if (!h1 || !h2) {

        cout << "Missing 2D histogram: " << quantity << endl;

        return;
    }

    TH2* hist1 = dynamic_cast<TH2*>(
        h1->Clone(Form("original2D_%s", quantity))
    );

    TH2* hist2 = dynamic_cast<TH2*>(
        h2->Clone(Form("repacked2D_%s", quantity))
    );

    hist1->SetDirectory(nullptr);
    hist2->SetDirectory(nullptr);

    TCanvas* c = new TCanvas(
        Form("canvas2D_%s", quantity),
        Form("%s 2D Comparison", quantity),
        1600, 800
    );

    c->Divide(2, 1);

    c->cd(1);

    gPad->SetLeftMargin(0.13);
    gPad->SetRightMargin(0.16);
    gPad->SetBottomMargin(0.13);
    gPad->SetTopMargin(0.10);
    gPad->SetLogz();
    gPad->SetGrid();

    hist1->SetTitle(
        Form("%s Original DIGIs;Channel;Value", quantity)
    );

    hist1->SetStats(false);
    hist1->SetMarkerStyle(7);
    hist1->Draw("COLZ");

    c->cd(2);

    gPad->SetLeftMargin(0.13);
    gPad->SetRightMargin(0.16);
    gPad->SetBottomMargin(0.13);
    gPad->SetTopMargin(0.10);
    gPad->SetLogz();
    gPad->SetGrid();

    hist2->SetTitle(
        Form("%s Repacked DIGIs;Channel;Value", quantity)
    );

    hist2->SetStats(111110);
    hist2->SetMarkerStyle(7);
    hist2->Draw("COLZ");

    saveCanvas(c, quantity, "_2D_comparison");

    cout << "Displayed and saved 2D comparison: " << quantity << endl;

}


// ============================================================
// Draw original vs repacked correlation
//
// IMPORTANT:
// This correlates histogram bin contents, not individual
// channel-level digi values.
// ============================================================

void drawCorrelation(
    TDirectory* dir1,
    TDirectory* dir2,
    const char* name1,
    const char* name2,
    const char* quantity
) {

    TH1* hOriginal =
        dynamic_cast<TH1*>(dir1->Get(name1));

    TH1* hRepacked =
        dynamic_cast<TH1*>(dir2->Get(name2));

    if (!hOriginal || !hRepacked) {

        cout << "Missing correlation histograms: "
             << quantity << endl;

        return;
    }

    if (hOriginal->GetNbinsX() != hRepacked->GetNbinsX()) {

        cout << "ERROR: Different bin numbers for "
             << quantity << endl;

        return;
    }

    int nBins = hOriginal->GetNbinsX();

    double minValue = 0.0;

    double maxValue = max(
        hOriginal->GetXaxis()->GetXmax(),
        hRepacked->GetXaxis()->GetXmax()
    );

    TH2D* hCorrelation = new TH2D(
        Form("hCorrelation_%s", quantity),
        Form("%s Correlation;Original %s;Repacked %s",
             quantity, quantity, quantity),
        nBins, minValue, maxValue,
        nBins, minValue, maxValue
    );

    // Compare corresponding histogram bin contents.

    for (int bin = 1; bin <= nBins; bin++) {

        double originalValue =
            hOriginal->GetBinContent(bin);

        double repackedValue =
            hRepacked->GetBinContent(bin);

        if (originalValue > 0 && repackedValue > 0) {

            hCorrelation->Fill(
                originalValue,
                repackedValue
            );

        }

    }

    TCanvas* c = new TCanvas(
        Form("canvasCorrelation_%s", quantity),
        Form("%s Correlation", quantity),
        1100, 900
    );

    gStyle->SetOptStat(1110);
    c->SetLeftMargin(0.13);
    c->SetRightMargin(0.16);
    c->SetBottomMargin(0.13);
    c->SetTopMargin(0.08);
    c->SetGrid();
    c->SetLogz();

    hCorrelation->SetStats(111110);
    //hCorrelation->SetMarkerStyle(20);
    hCorrelation->SetMarkerStyle(7);
    hCorrelation->SetMarkerSize(1);
    //hCorrelation->Draw("COLZ");
    hCorrelation->Draw("SCAT");  // Scatter plot
    hCorrelation->Draw("BOX");
    

    saveCanvas(c, quantity, "_correlation");

    cout << "Displayed and saved correlation: " << quantity << endl;

}


// ============================================================
// MAIN FUNCTION
// ============================================================

void compare_digis(

    const char* file1Name =
        "Digis_cassette_out.root",

    const char* file2Name =
        "Digis_Output_CassetteSim.root"

) {

    // --------------------------------------------------------
    // ROOT style
    // --------------------------------------------------------

    // Stat boxes are disabled for these comparison plots to prevent
    // overlapping/clipped boxes; axes, legends and colour scales are kept
    // inside canvases using explicit margins.
    gStyle->SetOptStat(0);
    gStyle->SetPalette(kBird);
    gStyle->SetTitleFontSize(0.045);
    gStyle->SetLabelSize(0.040, "XYZ");
    gStyle->SetTitleSize(0.045, "XYZ");
    gStyle->SetTitleOffset(1.25, "X");
    gStyle->SetTitleOffset(1.35, "Y");
    gStyle->SetCanvasDefW(1200);
    gStyle->SetCanvasDefH(900);


    // --------------------------------------------------------
    // Open ROOT files
    // --------------------------------------------------------

    TFile* file1 = TFile::Open(file1Name, "READ");

    TFile* file2 = TFile::Open(file2Name, "READ");

    if (!file1 || file1->IsZombie()) {

        cout << "ERROR: Cannot open file 1: "
             << file1Name << endl;

        return;
    }

    if (!file2 || file2->IsZombie()) {

        cout << "ERROR: Cannot open file 2: "
             << file2Name << endl;

        file1->Close();

        return;
    }


    // --------------------------------------------------------
    // Get plotsDigis directories
    // --------------------------------------------------------

    TDirectory* dir1 =
        dynamic_cast<TDirectory*>(
            file1->Get("DigisPlot")
        );

    TDirectory* dir2 =
        dynamic_cast<TDirectory*>(
            file2->Get("plotDigis")
        );

    if (!dir1 || !dir2) {

        cout << "ERROR: plotsDigis directory missing."
             << endl;

        return;
    }


    cout << "\n========================================\n";

    cout << " ORIGINAL vs REPACKED DIGI COMPARISON\n";

    cout << "========================================\n";

    cout << "File 1: " << file1Name << endl;

    cout << "File 2: " << file2Name << endl;


    // ========================================================
    // 1D HISTOGRAMS
    // ========================================================

    vector<Hist1DInfo> histograms1D = {

        {"h_adc",   "ADC",   "ADC"},
        {"h_adcm1", "ADCm1", "ADCm1"},
        {"h_tot",   "TOT",   "TOT"},
        {"h_toa",   "TOA",   "TOA"},
        {"h_tctp",  "TCTP",  "TCTP"}

    };

    cout << "\n========== 1D OVERLAYS ==========\n";

    for (const auto& h : histograms1D) {

        drawOverlay(
            dir1,
            dir2,
            h.name1,
            h.name2,
            h.title
        );

    }


    // ========================================================
    // 2D HISTOGRAMS SIDE BY SIDE
    // ========================================================

    vector<Hist2DInfo> histograms2D = {

        {"h2_adc",   "ADC_vs_Channel",   "ADC"},
        {"h2_adcm1", "ADCm1_vs_Channel", "ADCm1"},
        {"h2_tot",   "TOT_vs_Channel",   "TOT"},
        {"h2_toa",   "TOA_vs_Channel",   "TOA"}

    };

    cout << "\n========== 2D DISTRIBUTIONS ==========\n";

    for (const auto& h : histograms2D) {

        draw2DComparison(
            dir1,
            dir2,
            h.name1,
            h.name2,
            h.title
        );

    }


    // ========================================================
    // ORIGINAL vs REPACKED CORRELATION PLOTS
    // ========================================================

    cout << "\n========== 2D CORRELATIONS ==========\n";

    for (const auto& h : histograms1D) {

        drawCorrelation(
            dir1,
            dir2,
            h.name1,
            h.name2,
            h.title
        );

    }


    // ========================================================
    // FINISH
    // ========================================================

    cout << "\n========================================\n";

    cout << " COMPARISON COMPLETED\n";

    cout << " All plots displayed and saved as PNG and PDF in the current directory.\n";
    cout << " CM histograms are excluded.\n";

    cout << "========================================\n";

}