# K-015-s3 frag RESTORE: prep 직후 libcore 키 계산 + HIT 시 복원 (MISS면 그대로 컴파일).
# 호출 시점 변수: $W(사본) $B(빌드dir). $K015S3_KEY 를 후속 save 블록과 공유한다.
K015S3_CACHE_SH="$W/tools/k015s3_libcore_cache.sh"
[ -f "$K015S3_CACHE_SH" ] || { echo "거부: libcore 캐시 스크립트 없음 $K015S3_CACHE_SH"; exit 3; }
. "$K015S3_CACHE_SH"
K015S3_KEY=$(k015s3_key "$W") || { echo "거부: libcore 키 계산 실패"; exit 3; }
K015S3_CACHEDIR="$W/cache/libcore/$K015S3_KEY"
echo "K015s3 libcore key=$K015S3_KEY"
rm -f "$B/.libcore_hit"
if [ -f "$K015S3_CACHEDIR/objs.tar" ]; then
  k015s3_restore "$K015S3_CACHEDIR" "$B" > /dev/null || { echo "거부: libcore 복원 실패"; exit 3; }
  : > "$B/.libcore_hit"
  K015S3_NRES=$(ls "$B"/obj/*.o | wc -l)
  echo "K015s3 libcore cache HIT key=$K015S3_KEY objs=$K015S3_NRES" | tee "$B/k015s3_reuse.log"
else
  echo "K015s3 libcore cache MISS key=$K015S3_KEY" | tee "$B/k015s3_miss.log"
fi
