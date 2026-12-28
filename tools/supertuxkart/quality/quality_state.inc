// Included in the disposable adapter's anonymous namespace.
STKQualityDraw qdraw{};
int qrequested=0,qmode=0;
Mat qworld=identity(),qtex2=identity();
Array quv2{};
fenix::quality::ShadowMap qprev,qnext;
STKQualityStats qstats{};
bool qaa_done=false;
fenix::quality::Vec3 world3(const Vec& v){return {v[0],v[1],v[2]};}
