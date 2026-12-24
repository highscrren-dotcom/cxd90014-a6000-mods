FROM eclipse-temurin:8-jdk

RUN apt-get update \
    && apt-get install -y --no-install-recommends ca-certificates python3 unzip wget \
    && rm -rf /var/lib/apt/lists/*

ENV ANDROID_SDK_ROOT=/opt/android-sdk \
    ANDROID_HOME=/opt/android-sdk

RUN mkdir -p ${ANDROID_SDK_ROOT}/cmdline-tools \
    && wget -q -O /tmp/cmdtools.zip https://dl.google.com/android/repository/commandlinetools-linux-6858069_latest.zip \
    && unzip -q /tmp/cmdtools.zip -d ${ANDROID_SDK_ROOT}/cmdline-tools \
    && mv ${ANDROID_SDK_ROOT}/cmdline-tools/cmdline-tools ${ANDROID_SDK_ROOT}/cmdline-tools/tools \
    && rm /tmp/cmdtools.zip \
    && yes | ${ANDROID_SDK_ROOT}/cmdline-tools/tools/bin/sdkmanager --sdk_root=${ANDROID_SDK_ROOT} --licenses >/dev/null || true \
    && ${ANDROID_SDK_ROOT}/cmdline-tools/tools/bin/sdkmanager --sdk_root=${ANDROID_SDK_ROOT} \
        "platforms;android-16" "build-tools;30.0.2"

ENV PATH="${ANDROID_SDK_ROOT}/build-tools/30.0.2:${PATH}"

WORKDIR /src
ENTRYPOINT ["bash", "/src/SovietLensApp/build-apk.sh"]
