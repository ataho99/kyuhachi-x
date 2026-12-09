# K-015-s3 frag SAVE: t10 직후 (libcore 317 완성 시점) MISS면 저장. HIT면 생략.
# 호출 시점 변수: $W $B $K015S3_KEY $K015S3_CACHEDIR (restore 블록에서 설정).
if [ -f "$B/.libcore_hit" ]; then
  echo "K015s3 libcore cache HIT path: save 생략"
else
  mkdir -p "$K015S3_CACHEDIR" || { echo "거부: 캐시 dir 생성 실패"; exit 3; }
  k015s3_save "$W" "$B" "$K015S3_CACHEDIR" || { echo "거부: libcore 저장 실패"; exit 3; }
  echo "K015s3 libcore cache MISS key=$K015S3_KEY saved"
fi
# libcore 컴파일 단위 집계 (res '^0 ' + 직접컴파일 5종 로그). 증거용.
{
  echo -n "res0="
  grep -h '^0 ' "$B"/res_coreA.txt "$B"/res_coreB.txt "$B"/res_extra.txt "$B"/res_pz.txt "$B"/res_t10.txt 2>/dev/null | wc -l
  echo -n "resSkip="
  grep -h '^SKIP' "$B"/res_coreA.txt "$B"/res_coreB.txt "$B"/res_extra.txt "$B"/res_pz.txt "$B"/res_t10.txt 2>/dev/null | wc -l
} > "$B/k015s3_libcore_compiled.txt"
cat "$B/k015s3_libcore_compiled.txt"
