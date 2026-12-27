# Code signing policy

**Status** · The published Windows release 0.4.0 is unsigned. Signing is disabled. This project has no approved SignPath Foundation certificate. [Русский](#русский)

## Responsibility

[Dropflac](https://github.com/Dropflac) is the individual maintainer, committer, reviewer of external contributions and designated release approver. External contributions, changes to dependencies and build scripts must be reviewed before a signing request. Maintainers must use multi-factor authentication on GitHub and SignPath before signing.

## Build and verification

- The [Windows workflow](https://github.com/Dropflac/SteamControllerDesktop/actions/workflows/windows.yml) builds from the public source on GitHub-hosted Windows runners. It checks the toolchain, runs offline tests, checks product metadata and prepares a ZIP, an installer and SHA-256 checksums. Ordinary pushes and pull requests build unsigned packages.
- If the project is accepted, the planned provider is [SignPath.io](https://signpath.io/) for free code signing, with the certificate issued to [SignPath Foundation](https://signpath.org/). The maintainer must approve each request manually. The application and its two diagnostic tools are signed before packaging. The installer then needs a separate signature. Only project binaries are eligible. No driver is bundled.
- A signed build must pass Windows Authenticode validation, including the expected publisher and a timestamp. A failed signing check stops packaging. Release publication is separate and manual.
- Use [GitHub Releases](https://github.com/Dropflac/SteamControllerDesktop/releases) for distribution. Compare the downloaded file with the release checksums. Checksums alone do not authenticate the publisher. For signed files, check **Properties → Digital Signatures** and confirm the signature is valid.

[Privacy policy](PRIVACY.md) · [SignPath Foundation terms](https://signpath.org/terms)

## Русский

Публичная версия 0.4.0 не подписана. Подписание отключено, одобрения SignPath Foundation пока нет.

[Dropflac](https://github.com/Dropflac) ведёт проект, вносит изменения, проверяет сторонние предложения и отвечает за одобрение выпусков. Перед подписанием обязательны проверка изменений, включая зависимости и сценарии сборки, и двухфакторная аутентификация в GitHub и SignPath.

[GitHub Actions](https://github.com/Dropflac/SteamControllerDesktop/actions/workflows/windows.yml) собирает программу из открытых исходников на машинах GitHub под Windows. Обычные сборки проходят тесты и остаются без подписи.

После одобрения планируется использовать бесплатное подписание через [SignPath.io](https://signpath.io/) с сертификатом на имя [SignPath Foundation](https://signpath.org/). Владелец проекта должен вручную подтвердить каждый запрос. Сначала подписываются программа и две собственные утилиты, затем отдельно установщик. Драйвер в дистрибутив не входит. При ошибке проверки подписи, издателя или метки времени подготовка подписанных пакетов прекращается. Публикация выполняется отдельно.

Скачивайте файлы со [страницы выпусков](https://github.com/Dropflac/SteamControllerDesktop/releases). Контрольная сумма позволяет проверить целостность файла. Для подписанных файлов проверьте издателя и действительность подписи в разделе **Свойства → Цифровые подписи**.

[Политика конфиденциальности](PRIVACY.ru.md) · [Условия фонда](https://signpath.org/terms)
