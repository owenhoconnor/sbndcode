export ROOT_INCLUDE_PATH="$SBND_DATA/hyperons/genie_hyp_weights${ROOT_INCLUDE_PATH:+:$ROOT_INCLUDE_PATH}"
root -b -l -x << EOF
.L eventClassification.C
TChain *chain = new TChain("ana/tree")
chain->Add("$SBND_DATA/hyperons/dev/analyzer/anaOut_hyp.root") // tree number = 0
chain->Add("$SBND_DATA/hyperons/dev/analyzer/anaOut_prod.root") // tree number = 1
eventClassification t(chain);
t.Loop();
.q
EOF
