// 큰 창에서 조작 화면 둘레를 채우는 배경: 천천히 떠다니는 넓은 빛과 커서를 따라오는 은은한 빛.
// 눈길을 끌지 않도록 선, 점처럼 또렷한 무늬는 두지 않는다. build.bat 이 fxc 로 미리 컴파일한다
cbuffer C : register(b0) {
    float2 res; float time, scale;
    float2 lag; float halo, dark;          // lag: 커서를 부드럽게 따라가는 점(픽셀), halo: 커서가 창 안에 있는 정도
    float4 panel;                          // 조작 화면의 왼쪽 위와 크기 (픽셀)
    float4 bg, tint;                       // tint.a: 빛의 세기
};
Texture2D<float4> ui : register(t0);
float4 vs(uint id : SV_VertexID) : SV_Position { return float4(id == 1 ? 3 : -1, id == 2 ? -3 : 1, 0, 1); }
float hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
float blob(float2 q, float2 c, float r) { q -= c; return exp(-dot(q, q) / (r * r)); }
float4 ps(float4 pos : SV_Position) : SV_Target {
    float2 p = pos.xy, d = p - lag; float s = scale, r2 = dot(d, d) / (s * s), near = exp(-r2 / (330. * 330.)) * halo, t = time;
    // 조작 화면까지의 거리 (둥근 모서리)
    float2 b = panel.zw * .5, e = abs(p - panel.xy - b) - b + 18 * s; float sd = length(max(e, 0)) + min(max(e.x, e.y), 0) - 18 * s;
    // 떠다니는 빛: 화면 크기에 맞춘 넓은 덩어리 셋. 경계가 보이지 않을 만큼 넓고 느리다
    float2 q = (p - res * .5) / max(res.x, res.y);
    float drift = .75 * blob(q, float2(-.40 + .07 * sin(t * .11), -.16 + .06 * cos(t * .09)), .30) + .65 * blob(q, float2(.41 + .06 * cos(t * .08), .15 + .07 * sin(t * .10)), .32) + .35 * blob(q, float2(.10 * sin(t * .06), -.34), .26);
    float light = (.13 * drift + .13 * exp(-r2 / (300. * 300.)) * halo) * tint.a;
    float3 col = lerp(bg.rgb, tint.rgb, light);
    // 조작 화면: 둘레가 어두워지고, 커서가 가까운 모서리일수록 조금 밝다
    float o = max(sd, 0) / s, lit = .35 + .6 * near;
    col = lerp(col, bg.rgb * (dark > .5 ? .55 : .93), .75 * exp(-o / 26));
    col += (dark > .5 ? tint.rgb : tint.rgb - bg.rgb) * exp(-o / 9) * .18 * lit * tint.a;
    float inside = saturate(.5 - sd);
    if (inside > 0) { float3 c = ui.Load(int3(p - panel.xy, 0)).rgb; if (dark > .5) c += tint.rgb * exp(-sqrt(r2) / 170) * halo * .055 * tint.a; col = lerp(col, c, inside); }
    col = lerp(col, tint.rgb, exp(-abs(sd) / (.9 * s)) * saturate(.55 * lit + .1) * (dark > .5 ? .9 : .6));
    return float4(col + (hash(p + frac(time)) - .5) / 255, 1);   // 어두운 그러데이션의 줄무늬를 없앤다
}
